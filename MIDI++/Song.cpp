#include "Song.hpp"
#include <windows.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstring>
#include <deque>
#include <functional>
#include <numbers>
#include <queue>
#include <random>
#include <span>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

namespace {

    constexpr uint32_t NONE = UINT32_MAX;

    const char* const kGm[128] = {
        "Acoustic Grand Piano","Bright Acoustic Piano","Electric Grand Piano","Honky-tonk Piano","Electric Piano 1","Electric Piano 2","Harpsichord","Clavi","Celesta","Glockenspiel","Music Box","Vibraphone","Marimba","Xylophone","Tubular Bells","Dulcimer",
        "Drawbar Organ","Percussive Organ","Rock Organ","Church Organ","Reed Organ","Accordion","Harmonica","Tango Accordion","Acoustic Guitar (nylon)","Acoustic Guitar (steel)","Electric Guitar (jazz)","Electric Guitar (clean)","Electric Guitar (muted)","Overdriven Guitar","Distortion Guitar","Guitar harmonics",
        "Acoustic Bass","Electric Bass (finger)","Electric Bass (pick)","Fretless Bass","Slap Bass 1","Slap Bass 2","Synth Bass 1","Synth Bass 2","Violin","Viola","Cello","Contrabass","Tremolo Strings","Pizzicato Strings","Orchestral Harp","Timpani",
        "String Ensemble 1","String Ensemble 2","SynthStrings 1","SynthStrings 2","Choir Aahs","Voice Oohs","Synth Voice","Orchestra Hit","Trumpet","Trombone","Tuba","Muted Trumpet","French Horn","Brass Section","SynthBrass 1","SynthBrass 2",
        "Soprano Sax","Alto Sax","Tenor Sax","Baritone Sax","Oboe","English Horn","Bassoon","Clarinet","Piccolo","Flute","Recorder","Pan Flute","Blown Bottle","Shakuhachi","Whistle","Ocarina",
        "Lead 1 (square)","Lead 2 (sawtooth)","Lead 3 (calliope)","Lead 4 (chiff)","Lead 5 (charang)","Lead 6 (voice)","Lead 7 (fifths)","Lead 8 (bass + lead)","Pad 1 (new age)","Pad 2 (warm)","Pad 3 (polysynth)","Pad 4 (choir)","Pad 5 (bowed)","Pad 6 (metallic)","Pad 7 (halo)","Pad 8 (sweep)",
        "FX 1 (rain)","FX 2 (soundtrack)","FX 3 (crystal)","FX 4 (atmosphere)","FX 5 (brightness)","FX 6 (goblins)","FX 7 (echoes)","FX 8 (sci-fi)","Sitar","Banjo","Shamisen","Koto","Kalimba","Bag pipe","Fiddle","Shanai",
        "Tinkle Bell","Agogo","Steel Drums","Woodblock","Taiko Drum","Melodic Tom","Synth Drum","Reverse Cymbal","Guitar Fret Noise","Breath Noise","Seashore","Bird Tweet","Telephone Ring","Helicopter","Applause","Gunshot"
    };

    // READING 4 BYTES OF PURE MIDI MAGIC - OR COMPLETE GARBAGE
    uint32_t be32(const uint8_t* p) {
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3];
    }

    uint32_t le32(const uint8_t* p) {
        return (uint32_t(p[3]) << 24) | (uint32_t(p[2]) << 16) | (uint32_t(p[1]) << 8) | p[0];
    }

    uint16_t be16(const uint8_t* p) {
        return static_cast<uint16_t>((p[0] << 8) | p[1]);
    }

    bool vlq(const uint8_t*& p, const uint8_t* end, uint32_t& v) {
        v = 0;
        for (int i = 0; i < 4; ++i) {
            if (p >= end)
                return false;
            uint8_t b = *p++;
            v = (v << 7) | (b & 0x7F);
            if (!(b & 0x80))
                return true;
        }
        return false;
    }

    std::vector<uint8_t> read_file(const std::filesystem::path& path, int64_t maxBytes = 0x7FFFFFFF) {
        HANDLE h = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
        if (h == INVALID_HANDLE_VALUE)
            throw std::runtime_error("Unable to open file");
        LARGE_INTEGER size{};
        if (!GetFileSizeEx(h, &size) || size.QuadPart > maxBytes) {
            CloseHandle(h);
            throw std::runtime_error("File is too big");
        }
        std::vector<uint8_t> data(static_cast<size_t>(size.QuadPart));
        size_t done = 0;
        bool ok = true;
        while (ok && done < data.size()) {
            DWORD got = 0;
            DWORD want = static_cast<DWORD>(std::min<size_t>(data.size() - done, 64u << 20));
            ok = ReadFile(h, data.data() + done, want, &got, nullptr) && got;
            done += got;
        }
        CloseHandle(h);
        if (!ok)
            throw std::runtime_error("Error reading file");
        return data;
    }

    constexpr int kDrumChannel = 9;
    constexpr size_t kMaxTracks = 1u << 16;

    struct ProgramTrack {
        int program;
        uint32_t index;
    };

    struct ChannelTrack {
        std::vector<ProgramTrack> programs;
    };

    struct TrackChannels {
        std::array<ChannelTrack, 16> routes{};
        std::string instrumentName;
        bool usedOriginalIndex = false;

        uint32_t route(Song& song, uint32_t original, int channel, int program,
            std::vector<const ChannelTrack*>& channelByTrack) {
            auto& source = routes[channel];
            auto& programs = source.programs;
            if (!programs.empty()) {
                if (program < 0)
                    return programs.front().index;
                for (ProgramTrack& entry : programs) {
                    if (entry.program < 0 || entry.program == program) {
                        entry.program = program;
                        return entry.index;
                    }
                }
            }
            uint32_t index = original;
            if (usedOriginalIndex) {
                if (song.tracks.size() == kMaxTracks)
                    throw std::runtime_error("Invalid MIDI file: too many instrument tracks");
                index = static_cast<uint32_t>(song.tracks.size());
                song.tracks.emplace_back();
                channelByTrack.push_back(&source);
            }
            else {
                usedOriginalIndex = true;
                channelByTrack[index] = &source;
            }
            programs.push_back({ program, index });
            return index;
        }
    };

    struct Cursor {
        const uint8_t* p = nullptr;
        const uint8_t* e = nullptr;
        uint32_t tick = 0;
        uint32_t tempo = 0;
        uint8_t running = 0;
        uint8_t status = 0;
        uint8_t d1 = 0;
        uint8_t d2 = 0;
        uint8_t port = 0;
        std::array<uint8_t, 16> programs{};
    };

    struct Meta {
        uint32_t tsTick = UINT32_MAX;
        int tsNum = 4, tsDen = 4;
    };

    bool next(Cursor& c, SongTrack& info, TrackChannels& channels, Meta& meta) {
        while (c.p < c.e) {
            uint32_t delta;
            if (!vlq(c.p, c.e, delta) || c.p >= c.e)
                return false;
            c.tick = UINT32_MAX - c.tick < delta ? UINT32_MAX : c.tick + delta;

            uint8_t status = *c.p;
            if (status & 0x80) {
                ++c.p;
                if (status < 0xF0)
                    c.running = status;
            }
            else if (c.running) {
                status = c.running;
            }
            else {
                ++c.p;
                continue;
            }

            if (status < 0xF0) {
                ptrdiff_t need = (status & 0xE0) == 0xC0 ? 1 : 2;
                if (c.e - c.p < need)
                    return false;
                if ((c.p[0] & 0x80) || (need == 2 && (c.p[1] & 0x80)))
                    continue;
                const uint8_t d1 = c.p[0], d2 = need == 2 ? c.p[1] : 0;
                c.p += need;
                const uint8_t type = status & 0xF0;
                if (type != 0x80 && type != 0x90 && type != 0xC0 &&
                    !(type == 0xB0 && (d1 == 64 || d1 == 66))) {
                    continue;
                }
                c.status = status;
                c.d1 = d1;
                c.d2 = d2;
                return true;
            }

            if (status == 0xFF) {
                if (c.p >= c.e)
                    return false;
                const uint8_t type = *c.p++;
                uint32_t len;
                if (!vlq(c.p, c.e, len))
                    return false;
                const size_t take = std::min<size_t>(len, static_cast<size_t>(c.e - c.p));
                const uint8_t* m = c.p;
                c.p += take;
                if (type == 0x2F)
                    return false;
                if (type == 0x03 && info.name.empty()) {
                    info.name.assign(reinterpret_cast<const char*>(m), take);
                }
                else if (type == 0x04 && channels.instrumentName.empty()) {
                    channels.instrumentName.assign(reinterpret_cast<const char*>(m), take);
                }
                else if (type == 0x21 && take >= 1) {
                    c.port = m[0];
                }
                else if (type == 0x58 && take >= 4 && m[1] < 8 && c.tick < meta.tsTick) {
                    meta.tsTick = c.tick;
                    meta.tsNum = m[0];
                    meta.tsDen = 1 << m[1]; // WHO THE HELL ENCODES DENOMINATORS AS POWERS OF 2???
                }
                else if (type == 0x51 && take >= 3) {
                    c.status = 0xFF;
                    c.tempo = (uint32_t(m[0]) << 16) | (uint32_t(m[1]) << 8) | m[2];
                    return true;
                }
                continue;
            }

            if (status == 0xF0 || status == 0xF7) {
                // SYSEX: THE BLACK HOLE WHERE DEBUGGING TOOLS GO TO DIE
                uint32_t len;
                if (!vlq(c.p, c.e, len))
                    return false;
                c.p += std::min<size_t>(len, static_cast<size_t>(c.e - c.p));
                continue;
            }

            static constexpr uint8_t extra[16] = {
                0, 1, 2, 1, 0, 0,
                0, // Tune Request - REQUEST DENIED, KEYBOARD STILL OUT OF TUNE
                0, 0, 0, 0, 0, 0, 0, 0, 0
            };
            c.p += std::min<ptrdiff_t>(extra[status & 0x0F], c.e - c.p);
        }
        return false;
    }

    bool has_drum_label(std::string_view name) {
        if (name.empty())
            return false;
        std::string words = " ";
        for (unsigned char c : name) {
            if (std::isalnum(c))
                words.push_back(static_cast<char>(std::tolower(c)));
            else if (words.back() != ' ')
                words.push_back(' ');
        }
        if (words.back() != ' ')
            words.push_back(' ');
        if (words.find(" steel drums ") != std::string::npos)
            return false;
        constexpr std::string_view labels[] = {
            " drum ", " drums ", " drumkit ", " ezdrummer ", " superior drummer ",
            " bfd ", " percussion ", " snare ", " hi hat ", " hihat ", " cymbals "
        };
        return std::any_of(std::begin(labels), std::end(labels), [&](std::string_view label) {
            return words.find(label) != std::string::npos;
        });
    }

    bool route_instrument_events(Song& song, const std::vector<const ChannelTrack*>& channelByTrack,
        midi::NoteHandlingMode pairing, const std::atomic<bool>* cancel) {
        std::unordered_map<uint32_t, std::deque<uint32_t>> active;
        const bool lifo = pairing == midi::NoteHandlingMode::LIFO;
        size_t extraPedals = 0;
        for (size_t i = 0; i < song.size(); ++i) {
            if ((i & 0xffff) == 0 && cancel && cancel->load(std::memory_order_relaxed))
                return false;
            auto& event = song.ev[i];
            const uint32_t track = Song::track(event);
            const auto& programs = channelByTrack[track]->programs;
            if (programs.size() == 1)
                continue;
            const uint32_t kind = Song::kind(event);
            const uint32_t note = Song::note(event);
            const uint32_t key = (programs.front().index << 7) | note;
            if (kind == Song::On) {
                active[key].push_back(track);
            }
            else if (kind == Song::Off) {
                const auto found = active.find(key);
                if (found == active.end())
                    continue;
                auto& notes = found->second;
                event = Song::pack(kind, lifo ? notes.back() : notes.front(), note, Song::vel(event));
                if (lifo)
                    notes.pop_back();
                else
                    notes.pop_front();
            }
            else {
                // A channel pedal affects every instrument using that channel.
                extraPedals += programs.size() - 1;
            }
        }
        if (!extraPedals)
            return true;
        size_t i = song.size();
        size_t out = i + extraPedals;
        song.t.resize(out);
        song.ev.resize(out);
        while (i) {
            --i;
            if ((i & 0xffff) == 0 && cancel && cancel->load(std::memory_order_relaxed))
                return false;
            const int64_t time = song.t[i];
            const auto event = song.ev[i];
            if (Song::kind(event) == Song::Pedal) {
                const auto& programs = channelByTrack[Song::track(event)]->programs;
                for (auto it = programs.rbegin(); it != programs.rend(); ++it) {
                    song.t[--out] = time;
                    song.ev[out] = Song::pack(Song::Pedal, it->index, Song::note(event), Song::vel(event));
                }
            }
            else {
                song.t[--out] = time;
                song.ev[out] = event;
            }
        }
        return true;
    }

    void skip_notes(Song& song, midi::NoteHandlingMode pairing, double chance, std::mt19937_64& rng, bool beginner) {
        if (chance <= 0.0)
            return;
        auto& t = song.t;
        auto& ev = song.ev;
        const size_t n = t.size();
        std::uniform_real_distribution<double> u01(0.0, 1.0);
        struct Chain {
            uint32_t head = NONE;
            uint32_t tail = NONE;
        };
        const bool lifo = pairing == midi::NoteHandlingMode::LIFO;
        std::vector<Chain> chains(song.tracks.size() * 128);
        std::vector<uint32_t> link(n, NONE);
        std::vector<uint8_t> dead(n, 0);
        size_t chordEnd = 0;
        int bass = 0, treble = 127;
        std::array<int64_t, 128> previousAttack;
        previousAttack.fill(-1);
        std::array<size_t, 128> decidedThrough{};
        std::array<bool, 128> omitPitch{};
        const double repeatWindow = 30e9 / std::max(1.0, song.bpm);
        for (uint32_t i = 0; i < n; ++i) {
            if (beginner && i == chordEnd) {
                bass = 127;
                treble = 0;
                for (; chordEnd < n && t[chordEnd] == t[i]; ++chordEnd) {
                    if (Song::kind(ev[chordEnd]) == Song::On) {
                        bass = std::min(bass, Song::note(ev[chordEnd]));
                        treble = std::max(treble, Song::note(ev[chordEnd]));
                    }
                }
            }
            const uint32_t e = ev[i];
            const uint32_t k = Song::kind(e);
            if (k == Song::Pedal)
                continue;
            Chain& c = chains[static_cast<size_t>(Song::track(e)) * 128 + Song::note(e)];
            if (k == Song::On) {
                const int pitch = Song::note(e);
                bool omit;
                if (beginner) {
                    if (decidedThrough[pitch] != chordEnd) {
                        const bool inner = pitch > bass && pitch < treble;
                        const bool fastRepeat = bass == treble && previousAttack[pitch] >= 0 &&
                            t[i] - previousAttack[pitch] <= repeatWindow;
                        // Every track doubling this pitch shares the decision for this attack.
                        omitPitch[pitch] = (inner || (fastRepeat && !omitPitch[pitch])) &&
                            u01(rng) < chance * (inner ? 1.0 : 0.6);
                        decidedThrough[pitch] = chordEnd;
                        previousAttack[pitch] = t[i];
                    }
                    omit = omitPitch[pitch];
                }
                else {
                    omit = u01(rng) < chance;
                }
                if (omit) {
                    dead[i] = 1;
                    ++song.skipped;
                    if (beginner)
                        --song.tracks[Song::track(e)].notes;
                }
                if (lifo) {
                    link[i] = c.head;
                    c.head = i;
                }
                else if (c.tail == NONE) {
                    c.head = c.tail = i;
                }
                else {
                    link[c.tail] = i;
                    c.tail = i;
                }
                continue;
            }
            const uint32_t on = c.head;
            if (on == NONE) {
                dead[i] = 1;
                continue;
            }
            c.head = link[on];
            if (!lifo && c.head == NONE)
                c.tail = NONE;
            if (dead[on])
                dead[i] = 1;
        }
        size_t w = 0;
        for (size_t i = 0; i < n; ++i)
            if (!dead[i]) {
                t[w] = t[i];
                ev[w] = ev[i];
                ++w;
            }
        t.resize(w);
        ev.resize(w);
    }

    void humanize_manual(Song& song, const midi::LegitModeSettings& legit, midi::NoteHandlingMode pairing) {
        auto& t = song.t;
        const auto& ev = song.ev;
        std::mt19937_64 rng(std::random_device{}());
        std::uniform_real_distribution<double> u01(0.0, 1.0);
        const double variation = std::clamp(legit.TIMING_VARIATION, 0.0, 1.0);
        const double pause = std::clamp(legit.EXTRA_DELAY_CHANCE, 0.0, 1.0);
        const double pmin = std::max(0.0, std::min(legit.EXTRA_DELAY_MIN, legit.EXTRA_DELAY_MAX));
        const double pmax = std::max(legit.EXTRA_DELAY_MIN, legit.EXTRA_DELAY_MAX);
        int64_t prevOld = 0, prevNew = 0;
        for (size_t i = 0; i < t.size();) {
            const int64_t t0 = t[i];
            size_t j = i;
            bool note = false;
            for (; j < t.size() && t[j] == t0; ++j)
                note |= Song::kind(ev[j]) == Song::On;
            const double stretch = 1.0 + (u01(rng) * 2.0 - 1.0) * variation;
            int64_t next = prevNew + static_cast<int64_t>(static_cast<double>(t0 - prevOld) * stretch);
            if (note && pause > 0.0 && u01(rng) < pause)
                next += static_cast<int64_t>((pmin + u01(rng) * (pmax - pmin)) * 1e9);
            next = std::max(next, prevNew);
            std::fill(t.begin() + i, t.begin() + j, next);
            prevOld = t0;
            prevNew = next;
            i = j;
        }
        skip_notes(song, pairing, std::clamp(legit.NOTE_SKIP_CHANCE, 0.0, 1.0), rng, false);
    }

    struct PerformanceStyle {
        int attackMs;
        int releaseMs;
        int rubatoMs;
        int velocity;
        int legatoMs;
    };

    PerformanceStyle performance_style(midi::PerformancePreset preset) {
        using enum midi::PerformancePreset;
        switch (preset) {
        case Beginner: return { 36, 26, 52, 12, -14 };
        case Intermediate: return { 11, 14, 21, 5, 3 };
        case Maestro: return { 7, 10, 15, 4, 9 };
        case Superman: return { 5, 7, 0, 0, 0 };
        default: return { 0, 0, 0, 0, 0 };
        }
    }

    int64_t chord_attack_limit(double bpm) {
        constexpr int64_t maxShift = 55'000'000;
        return std::min<int64_t>(maxShift, std::llround(0.10 * 60e9 / std::max(1.0, bpm)));
    }

    void vary_chord_attacks(std::span<int64_t> times, int64_t center, int64_t first, int64_t last, std::mt19937_64& rng) {
        std::uniform_real_distribution<double> edge(0.75, 1.0);
        first = center - std::llround((center - first) * edge(rng));
        last = center + std::llround((last - center) * edge(rng));
        const size_t intervals = times.size() - 1;
        const double step = static_cast<double>(last - first) / intervals;
        std::uniform_real_distribution<double> jitter(-0.4, 0.4);
        times.front() = first;
        times.back() = last;
        for (size_t i = 1; i < intervals; ++i)
            times[i] = first + std::llround(step * (static_cast<double>(i) + jitter(rng)));
        std::shuffle(times.begin(), times.end(), rng);
    }

    bool shape_beginner_tempo(Song& song, int rubatoMs, std::mt19937_64& rng, const std::atomic<bool>* cancel) {
        constexpr int64_t nsPerMs = 1'000'000;
        const double phraseLength = 8.0 * 60e9 / std::max(1.0, song.bpm);
        std::uniform_int_distribution<int64_t> pauseMs(85, 140);
        std::uniform_int_distribution<int64_t> intervalMs(1800, 3600);
        int64_t nextPause = intervalMs(rng) * nsPerMs;
        int64_t lag = 0, previousScore = 0, previousPlayed = 0;
        for (size_t first = 0; first < song.t.size();) {
            if (cancel && cancel->load(std::memory_order_relaxed))
                return false;
            const int64_t at = song.t[first], elapsed = at - previousScore;
            size_t end = first;
            bool hasAttack = false;
            for (; end < song.t.size() && song.t[end] == at; ++end)
                hasAttack |= Song::kind(song.ev[end]) == Song::On;
            lag = std::max<int64_t>(0, lag - elapsed / 5);
            if (hasAttack && at >= nextPause) {
                lag += pauseMs(rng) * nsPerMs;
                nextPause = at + intervalMs(rng) * nsPerMs;
            }
            const int64_t rubato = std::llround(rubatoMs * nsPerMs * std::sin(2 * std::numbers::pi * at / phraseLength));
            // Move the phrase before spreading chord notes so dense score positions cannot swallow the hesitation.
            const int64_t played = std::max(at + lag + rubato, first ? previousPlayed + std::max<int64_t>(1, elapsed / 2) : 0);
            std::fill(song.t.begin() + first, song.t.begin() + end, played);
            previousScore = at;
            previousPlayed = played;
            first = end;
        }
        return true;
    }

    bool vary_chord_releases(Song& song, const std::vector<int64_t>& scoreTimes, midi::NoteHandlingMode pairing,
        const std::atomic<bool>* cancel);

    bool humanize_performance(Song& song, const LoadOptions& options, const std::atomic<bool>* cancel) {
        const auto preset = options.legit.preset;
        const auto style = performance_style(preset);
        const bool stylized = style.attackMs > 0;
        const bool beginner = preset == midi::PerformancePreset::Beginner;
        if (beginner) {
            if (options.legit.beginnerMistakes) {
                std::mt19937_64 omissions(43);
                skip_notes(song, options.pairing, 0.16, omissions, true);
            }
            std::mt19937_64 phrasing(42);
            if (!shape_beginner_tempo(song, style.rubatoMs, phrasing, cancel))
                return false;
        }
        // Each event in a group has the same score timestamp, so reordering the group keeps these indexes valid.
        const auto scoreTimes = options.legit.staggerChords ? song.t : std::vector<int64_t>{};
        std::mt19937_64 rng(42);
        std::mt19937_64 chordTiming(44);
        std::uniform_real_distribution<double> unit(0.0, 1.0);
        std::uniform_int_distribution<int> accent(-style.velocity, style.velocity);
        const double phraseLength = 8.0 * 60e9 / std::max(1.0, song.bpm);
        constexpr int64_t nsPerMs = 1'000'000;
        struct TimedEvent {
            int64_t time;
            uint32_t event;
            size_t nextOnKey = 0;
            bool severalOnKey = false;
        };
        std::vector<TimedEvent> group;
        std::vector<uint32_t> firstByNote(song.tracks.size() * 128, NONE);
        int64_t previous = 0;
        for (size_t first = 0; first < song.t.size();) {
            if (cancel && cancel->load(std::memory_order_relaxed))
                return false;
            const int64_t at = song.t[first];
            size_t end = first;
            bool hasPedal = false;
            size_t attacks = 0, pitches = 0;
            std::array<bool, 128> hasPitch{};
            for (; end < song.t.size() && song.t[end] == at; ++end) {
                const auto event = song.ev[end];
                hasPedal |= Song::kind(event) == Song::Pedal;
                if (Song::kind(event) == Song::On) {
                    ++attacks;
                    const int note = Song::note(event);
                    auto& present = hasPitch[note];
                    pitches += !present;
                    present = true;
                }
            }
            const bool spread = options.legit.staggerChords && pitches >= 2;
            if (!stylized && !spread) {
                previous = at;
                first = end;
                continue;
            }
            // Keep successive score positions disjoint, even in a very dense passage.
            const int64_t before = first ? (at - previous) / 3 : at;
            const int64_t after = end < song.t.size() ? (song.t[end] - at) / 3 : 100 * nsPerMs;
            auto bounded = [&](double ms) { return at + std::clamp<int64_t>(std::llround(ms * nsPerMs), -before, after); };
            const double phrase = beginner ? 0.0 : style.rubatoMs * std::sin(2 * std::numbers::pi * at / phraseLength);
            const int64_t sharedTime = bounded(phrase);
            std::array<int64_t, 128> attackTimes{};
            if (spread) {
                // Midpoints leave each attack on its side of the neighboring score positions.
                const int64_t windowStart = first ? at - (at - previous) / 2 : 0;
                const int64_t windowEnd = end < song.t.size() ? at + (song.t[end] - at - 1) / 2 : at + after;
                const int64_t limit = chord_attack_limit(song.bpm_at(at));
                const int64_t start = std::max(windowStart, sharedTime - limit);
                const int64_t finish = std::min(windowEnd, sharedTime + limit);
                std::array<int64_t, 128> shuffledTimes{};
                vary_chord_attacks(std::span(shuffledTimes.data(), pitches), sharedTime, start, finish, chordTiming);
                size_t rank = 0;
                for (int pitch = 0; pitch < 128; ++pitch) {
                    if (hasPitch[pitch])
                        attackTimes[pitch] = shuffledTimes[rank++];
                }
            }
            group.clear();
            for (size_t i = first; i < end; ++i) {
                const uint32_t event = song.ev[i];
                const auto kind = Song::kind(event);
                int64_t time = sharedTime;
                if (kind != Song::Pedal && (!hasPedal || spread)) {
                    const auto slot = static_cast<size_t>(Song::track(event)) * 128 + Song::note(event);
                    auto& firstOnKey = firstByNote[slot];
                    const bool repeated = firstOnKey != NONE && firstOnKey >= first;
                    if (repeated) {
                        auto& earlier = group[firstOnKey - first];
                        earlier.time = sharedTime;
                        earlier.severalOnKey |= earlier.nextOnKey != 0;
                        earlier.nextOnKey = i - first;
                    }
                    else if (kind == Song::On) {
                        if (spread)
                            time = attackTimes[Song::note(event)];
                        else if (stylized && attacks == 1)
                            time = bounded(phrase + (at == 0 ? unit(rng) : 2 * unit(rng) - 1) * style.attackMs);
                    }
                    else if (stylized && !hasPedal) {
                        time = bounded(phrase + style.legatoMs + (2 * unit(rng) - 1) * style.releaseMs);
                    }
                    if (!repeated)
                        firstOnKey = static_cast<uint32_t>(i);
                }
                uint32_t played = event;
                if (kind == Song::On && style.velocity) {
                    const int velocity = std::clamp(Song::vel(event) + accent(rng), 1, 127);
                    played = Song::pack(kind, Song::track(event), Song::note(event), velocity);
                }
                group.push_back({ time, played });
            }
            // A release followed by a fresh attack can use the available gap on either side.
            for (auto& item : group) {
                if (!item.nextOnKey || item.severalOnKey || Song::kind(item.event) != Song::Off)
                    continue;
                auto& next = group[item.nextOnKey];
                if (Song::kind(next.event) == Song::On) {
                    if (spread) {
                        const int64_t attack = attackTimes[Song::note(next.event)];
                        item.time = std::min(item.time, attack);
                        next.time = attack;
                    }
                    else if (stylized) {
                        item.time = std::max(at - before, sharedTime - 2 * nsPerMs);
                        next.time = std::min(at + after, sharedTime + 2 * nsPerMs);
                    }
                }
            }
            if (group.size() > 1)
                std::stable_sort(group.begin(), group.end(), [](const TimedEvent& a, const TimedEvent& b) { return a.time < b.time; });
            if (spread)
                song.staggeredChords.emplace_back(first, end);
            for (size_t i = first; i < end; ++i) {
                song.t[i] = group[i - first].time;
                song.ev[i] = group[i - first].event;
            }
            previous = at;
            first = end;
        }
        return vary_chord_releases(song, scoreTimes, options.pairing, cancel);
    }

    int64_t shorten_chord_hold(int64_t duration, std::mt19937_64& rng) {
        std::uniform_int_distribution<int> percentHundredths(400, 900);
        return duration - std::llround(duration * (percentHundredths(rng) / 10000.0));
    }

    bool vary_chord_releases(Song& song, const std::vector<int64_t>& scoreTimes, midi::NoteHandlingMode pairing,
        const std::atomic<bool>* cancel) {
        if (song.staggeredChords.empty())
            return true;
        struct Key {
            uint32_t head = NONE, tail = NONE;
            uint32_t release = NONE;
            int64_t releaseAt = 0;
            int64_t previous = 0;
        };
        struct Release { int64_t at; uint32_t index; };
        std::vector<uint32_t> links(song.size(), NONE);
        std::vector<bool> changed(song.size()), chordAttack(song.size());
        for (auto [first, end] : song.staggeredChords)
            std::fill(chordAttack.begin() + first, chordAttack.begin() + end, true);
        std::unordered_map<uint32_t, Key> keys;
        std::vector<Release> releases;
        std::mt19937_64 rng(45);
        const bool lifo = pairing == midi::NoteHandlingMode::LIFO;
        auto save_release = [&](const Key& key, int64_t at) {
            if (at != song.t[key.release]) {
                changed[key.release] = true;
                releases.push_back({ at, key.release });
            }
        };
        for (uint32_t i = 0; i < song.size(); ++i) {
            if ((i & 0xffff) == 0 && cancel && cancel->load(std::memory_order_relaxed))
                return false;
            const uint32_t event = song.ev[i];
            const auto kind = Song::kind(event);
            if (kind == Song::Pedal)
                continue;
            const int64_t at = song.t[i];
            auto& key = keys[Song::pack(0, Song::track(event), Song::note(event), 0)];
            // Finish the preceding release before processing the next event on this key.
            if (key.release != NONE) {
                key.previous = std::min(key.releaseAt, at);
                save_release(key, key.previous);
                key.release = NONE;
            }
            if (kind == Song::On) {
                if (lifo || key.head == NONE) {
                    links[i] = key.head;
                    key.head = i;
                }
                else {
                    links[key.tail] = i;
                }
                if (!lifo)
                    key.tail = i;
            }
            else if (key.head != NONE) {
                const uint32_t on = key.head;
                key.head = links[on];
                if (chordAttack[on]) {
                    const int64_t duration = scoreTimes[i] - scoreTimes[on];
                    const int64_t varied = song.t[on] + shorten_chord_hold(duration, rng);
                    key.release = i;
                    key.releaseAt = std::max(varied, key.previous);
                }
            }
            key.previous = at;
        }
        for (const auto& item : keys)
            if (item.second.release != NONE)
                save_release(item.second, item.second.releaseAt);
        if (releases.empty())
            return true;

        std::sort(releases.begin(), releases.end(), [](const Release& a, const Release& b) {
            return a.at != b.at ? a.at < b.at : a.index < b.index;
        });
        std::vector<int64_t> times;
        std::vector<uint32_t> events;
        times.reserve(song.size());
        events.reserve(song.size());
        auto append = [&](int64_t time, uint32_t index) {
            times.push_back(time);
            events.push_back(song.ev[index]);
        };
        auto release = releases.begin();
        for (uint32_t i = 0; i < song.size(); ++i) {
            if (changed[i])
                continue;
            while (release != releases.end() &&
                (release->at < song.t[i] || (release->at == song.t[i] && release->index < i))) {
                append(release->at, release->index);
                ++release;
            }
            append(song.t[i], i);
        }
        for (; release != releases.end(); ++release)
            append(release->at, release->index);
        for (auto& range : song.staggeredChords) {
            range = {
                static_cast<size_t>(std::lower_bound(times.begin(), times.end(), song.t[range.first]) - times.begin()),
                static_cast<size_t>(std::upper_bound(times.begin(), times.end(), song.t[range.second - 1]) - times.begin())
            };
        }
        song.t = std::move(times);
        song.ev = std::move(events);
        return true;
    }

    bool finalize_song(Song& song, const LoadOptions& opt, const std::atomic<bool>* cancel) {
        song.performancePreset = opt.legit.preset;
        if (opt.legit.preset == midi::PerformancePreset::Manual)
            humanize_manual(song, opt.legit, opt.pairing);
        const bool stylized = opt.legit.enabled() && opt.legit.preset != midi::PerformancePreset::Manual;
        if ((stylized || opt.legit.staggerChords) && !humanize_performance(song, opt, cancel))
            return false;
        song.notes -= song.skipped;
        song.length = song.t.empty() ? 0 : song.t.back();
        for (uint32_t i = 0; i < song.ev.size(); ++i)
            if (Song::kind(song.ev[i]) == Song::Pedal)
                song.pedals.push_back(i);

        if (song.t.size() <= 4'000'000) {
            const size_t count = song.t.size();
            song.len.assign(count, 0);
            std::vector<uint32_t> head(song.tracks.size() * 128, NONE), tail(head.size(), NONE), link(count, NONE);
            auto ms = [](int64_t ns) { return static_cast<uint32_t>(std::clamp<int64_t>(ns / 1'000'000, 0, UINT32_MAX)); };
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t e = song.ev[i];
                const uint32_t k = Song::kind(e);
                if (k == Song::Pedal)
                    continue;
                const size_t slot = static_cast<size_t>(Song::track(e)) * 128 + static_cast<size_t>(Song::note(e));
                if (k == Song::On) {
                    if (tail[slot] == NONE)
                        head[slot] = i;
                    else
                        link[tail[slot]] = i;
                    tail[slot] = i;
                }
                else if (head[slot] != NONE) {
                    const uint32_t on = head[slot];
                    head[slot] = link[on];
                    if (head[slot] == NONE)
                        tail[slot] = NONE;
                    song.len[on] = ms(song.t[i] - song.t[on]);
                }
            }
            for (size_t slot = 0; slot < head.size(); ++slot)
                for (uint32_t on = head[slot]; on != NONE; on = link[on])
                    song.len[on] = ms(song.length - song.t[on]);
        }

        {
            constexpr int64_t window = 100'000'000;
            size_t lo = 0;
            uint64_t inWindow = 0, best = 0;
            for (size_t i = 0; i < song.t.size(); ++i) {
                if (Song::kind(song.ev[i]) != Song::On)
                    continue;
                ++inWindow;
                while (song.t[i] - song.t[lo] > window) {
                    if (Song::kind(song.ev[lo]) == Song::On)
                        --inWindow;
                    ++lo;
                }
                best = std::max(best, inWindow);
            }
            song.peakNotesPerSec = static_cast<double>(best) * 1e9 / window;
        }

        return true;
    }

    std::shared_ptr<Song> load_note_sequence(const std::filesystem::path& path, const LoadOptions& opt,
        std::atomic<int>* progress, const std::atomic<bool>* cancel) {
        constexpr int maxFileBytes = 4 * 1024 * 1024;
        constexpr int maxTimeMs = 60 * 60 * 1000;
        constexpr int64_t nsPerMs = 1'000'000;
        using Json = nlohmann::json;
        const auto data = read_file(path, maxFileBytes);
        const auto score = Json::parse(data.begin(), data.end(), [](int depth, Json::parse_event_t, Json&) {
            if (depth > 4)
                throw std::runtime_error("Note sequence contains an unexpected nested value");
            return true;
        });
        auto number = [](const Json& object, const char* key, int min, int max) {
            const auto value = object.find(key);
            if (value == object.end() || !value->is_number_integer())
                throw std::runtime_error(std::string("Expected an integer for ") + key);
            const double n = value->get<double>();
            if (n < min || n > max)
                throw std::runtime_error(std::string("Out of range: ") + key);
            return static_cast<int>(n);
        };
        if (!score.is_object() || number(score, "version", 1, 1) != 1)
            throw std::runtime_error("Unsupported note sequence format");
        const auto notes = score.find("notes");
        if (notes == score.end() || !notes->is_array() || notes->empty() || notes->size() > 20'000)
            throw std::runtime_error("Expected between 1 and 20000 notes");

        struct Event { int64_t at; uint32_t data; };
        std::vector<Event> events;
        events.reserve(notes->size() * 2);
        size_t index = 0;
        for (const auto& note : *notes) {
            if (cancel && cancel->load(std::memory_order_relaxed))
                return nullptr;
            ++index;
            try {
                if (!note.is_object())
                    throw std::runtime_error("Expected a note object");
                const auto start = number(note, "start_ms", 0, maxTimeMs - 1);
                const auto duration = number(note, "duration_ms", 1, maxTimeMs - start);
                const auto pitch = number(note, "note", 0, 127);
                const auto velocity = number(note, "velocity", 1, 127);
                events.push_back({ start * nsPerMs, Song::pack(Song::On, 0, pitch, velocity) });
                events.push_back({ (start + duration) * nsPerMs, Song::pack(Song::Off, 0, pitch, 0) });
            }
            catch (const std::runtime_error& e) {
                throw std::runtime_error("Note " + std::to_string(index) + ": " + e.what());
            }
        }
        std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
            return a.at != b.at ? a.at < b.at : Song::kind(a.data) < Song::kind(b.data);
        });

        auto song = std::make_shared<Song>();
        song->path = path;
        song->fileBytes = data.size();
        song->bpm = score.contains("bpm") ? number(score, "bpm", 20, 400) : 120;
        song->tempos.emplace_back(0, song->bpm);
        song->notes = notes->size();
        song->tracks.push_back({ "Model", gm_name(0), 0, 0, song->notes });
        song->t.reserve(events.size());
        song->ev.reserve(events.size());
        for (const auto& event : events) {
            song->t.push_back(event.at);
            song->ev.push_back(event.data);
        }
        if (!finalize_song(*song, opt, cancel))
            return nullptr;
        if (progress)
            progress->store(100, std::memory_order_relaxed);
        return song;
    }

}

const char* gm_name(int program) {
    return program >= 0 && program < 128 ? kGm[program] : "Unknown";
}

bool is_note_sequence_file(const std::filesystem::path& path) {
    return _wcsicmp(path.extension().c_str(), L".json") == 0 &&
        _wcsicmp(path.stem().extension().c_str(), L".notes") == 0;
}

size_t Song::index_at(int64_t ns) const {
    return static_cast<size_t>(std::lower_bound(t.begin(), t.end(), ns) - t.begin());
}

double Song::bpm_at(int64_t ns) const {
    auto it = std::upper_bound(tempos.begin(), tempos.end(), ns, [](int64_t v, const auto& p) { return v < p.first; });
    return it == tempos.begin() ? bpm : std::prev(it)->second;
}

std::shared_ptr<Song> make_song_cue(const Song& source, SongCue cue, int64_t position,
    const std::vector<bool>& enabled) {
    constexpr int64_t ms = 1'000'000;
    constexpr int64_t phrase = 2000 * ms;
    constexpr int64_t chord = 55 * ms;
    auto audible = [&](size_t i) {
        const uint32_t e = source.ev[i];
        const size_t track = Song::track(e);
        return Song::kind(e) == Song::On && track < enabled.size() && enabled[track];
    };

    size_t first = 0, end = source.size();
    int64_t origin = 0;
    if (cue == SongCue::Intro) {
        while (first < end && !audible(first))
            ++first;
        if (first == end)
            return nullptr;
        end = source.index_at(source.t[first] + phrase);
    }
    else {
        if (cue == SongCue::Repeat)
            end = static_cast<size_t>(std::upper_bound(source.t.begin(), source.t.end(), position) - source.t.begin());
        while (end && !audible(end - 1))
            --end;
        if (!end)
            return nullptr;
        const int64_t last = source.t[end - 1];
        const auto group = std::lower_bound(source.staggeredChords.begin(), source.staggeredChords.end(), end - 1,
            [](const auto& range, size_t index) { return range.second <= index; });
        if (cue != SongCue::Ending && group != source.staggeredChords.end() && group->first < end) {
            first = group->first;
            end = group->second;
        }
        else {
            first = source.index_at(last - (cue == SongCue::Ending ? phrase : chord));
        }
        while (!audible(first))
            ++first;
        origin = source.t[first];
    }

    struct Event { int64_t time; uint32_t data; uint32_t hold = 0; };
    std::vector<Event> events;
    auto add_note = [&](uint32_t data, int64_t at, uint32_t hold) {
        events.push_back({ at, data, hold });
        events.push_back({ at + hold * ms, Song::pack(Song::Off, Song::track(data), Song::note(data), 0) });
    };
    if (cue == SongCue::Fade) {
        std::array<uint32_t, 128> pitches{};
        for (size_t i = first; i < end; ++i)
            if (audible(i))
                pitches[Song::note(source.ev[i])] = source.ev[i];
        std::vector<uint32_t> voicing;
        for (uint32_t pitch : pitches)
            if (pitch)
                voicing.push_back(pitch);
        // Keep both ends of the voicing when the closing chord is very dense.
        constexpr std::array<int64_t, 5> attacks{ 0, 112, 205, 282, 346 };
        const size_t voices = std::min(attacks.size(), voicing.size());
        constexpr int64_t echoAt = 1080;
        constexpr uint32_t echoHold = 1250;
        for (size_t i = 0; i < voices; ++i) {
            const uint32_t e = voicing[voices == 1 ? 0 : i * (voicing.size() - 1) / (voices - 1)];
            const int velocity = std::max(1, Song::vel(e) * (80 - 7 * static_cast<int>(i)) / 100);
            const int64_t release = i + 1 == voices ? 920 : 1300 + 85 * static_cast<int64_t>(i);
            add_note(Song::pack(Song::On, Song::track(e), Song::note(e), velocity),
                attacks[i] * ms, static_cast<uint32_t>(release - attacks[i]));
            if (i + 1 == voices) {
                const int echoVelocity = std::max(1, velocity * 2 / 5);
                add_note(Song::pack(Song::On, Song::track(e), Song::note(e), echoVelocity), echoAt * ms, echoHold);
            }
        }
        constexpr int64_t release = (echoAt + echoHold) * ms;
        constexpr int64_t fadeStart = 420 * ms;
        constexpr int steps = 24;
        for (int i = 1; i <= steps; ++i) {
            const double progress = static_cast<double>(i) / steps;
            const double gain = 1 - progress * progress * (3 - 2 * progress);
            events.push_back({ fadeStart + (release - fadeStart) * i / steps,
                Song::pack(Song::Expression, 0, 0, static_cast<int>(std::lround(127 * gain))) });
        }
    }
    else if (cue == SongCue::Intro) {
        size_t chordStart = first, previous = first;
        auto distinct = [&](size_t a, size_t b) { return Song::note(source.ev[a]) != Song::note(source.ev[b]); };
        for (size_t i = first + 1; i < end; ++i) {
            if (!audible(i))
                continue;
            if (source.t[i] - source.t[previous] <= chord && distinct(i, previous)) {
                chordStart = previous;
                break;
            }
            previous = i;
        }
        size_t chordEnd = std::min(end, source.index_at(source.t[chordStart] + chord + 1));
        for (const auto& group : source.staggeredChords) {
            if (group.first >= end)
                break;
            size_t note = group.first;
            while (note < group.second && !audible(note))
                ++note;
            if (note >= end || note == group.second)
                continue;
            size_t other = note + 1;
            while (other < group.second && (!audible(other) || !distinct(note, other)))
                ++other;
            if (other < group.second) {
                chordStart = note;
                chordEnd = group.second;
                break;
            }
        }
        std::array<uint32_t, 128> pitches{};
        for (size_t i = chordStart; i < chordEnd; ++i) {
            if (audible(i) && !pitches[Song::note(source.ev[i])])
                pitches[Song::note(source.ev[i])] = source.ev[i];
        }
        std::vector<uint32_t> voicing;
        for (uint32_t pitch : pitches)
            if (pitch)
                voicing.push_back(pitch);

        const int64_t step = std::clamp(1800 * ms / static_cast<int64_t>(voicing.size()), 35 * ms, 145 * ms);
        for (size_t i = 0; i < voicing.size(); ++i)
            add_note(voicing[i], static_cast<int64_t>(i) * step, static_cast<uint32_t>(step / ms - 12));
        if (voicing.size() > 1) {
            const int64_t arpeggioEnd = static_cast<int64_t>(voicing.size()) * step;
            const int64_t chordAttack = arpeggioEnd + 100 * ms;
            const int64_t limit = chord_attack_limit(source.bpm_at(source.t[chordStart]));
            std::mt19937_64 rng(std::random_device{}());
            std::array<int64_t, 128> shuffledTimes{};
            vary_chord_attacks(std::span(shuffledTimes.data(), voicing.size()), chordAttack,
                std::max(arpeggioEnd, chordAttack - limit), chordAttack + limit, rng);
            for (size_t i = 0; i < voicing.size(); ++i) {
                const auto hold = static_cast<uint32_t>(shorten_chord_hold(320, rng));
                add_note(voicing[i], shuffledTimes[i], hold);
            }
        }
    }
    else {
        for (size_t i = first; i < end; ++i) {
            if (!audible(i))
                continue;
            const uint32_t hold = i < source.len.size() ? source.len[i] : 240;
            const int64_t at = source.t[i] - origin;
            const auto limit = static_cast<uint32_t>(std::min<int64_t>(1100, 2450 - at / ms));
            add_note(source.ev[i], at, std::clamp<uint32_t>(hold, 45, limit));
        }
    }
    std::stable_sort(events.begin(), events.end(), [](const Event& a, const Event& b) {
        return a.time != b.time ? a.time < b.time : Song::kind(a.data) < Song::kind(b.data);
    });
    auto result = std::make_shared<Song>();
    result->tracks = source.tracks;
    result->length = events.back().time;
    result->t.reserve(events.size());
    result->ev.reserve(events.size());
    result->len.reserve(events.size());
    for (const Event& e : events) {
        result->t.push_back(e.time);
        result->ev.push_back(e.data);
        result->len.push_back(e.hold);
    }
    return result;
}

void Song::notes_and_durations(std::vector<int>& noteList, std::vector<double>& durations, size_t limit) const {
    noteList.clear();
    durations.clear();
    const uint64_t stride = std::max<uint64_t>(1, notes / std::max<size_t>(1, limit));
    std::unordered_map<uint32_t, int64_t> open;
    uint64_t ordinal = 0;
    for (size_t i = 0; i < t.size(); ++i) {
        const uint32_t e = ev[i];
        const uint32_t k = Song::kind(e);
        if (k == Pedal)
            continue;
        const uint32_t key = (static_cast<uint32_t>(Song::track(e)) << 7) | Song::note(e);
        if (k == On) {
            if (ordinal++ % stride == 0)
                open[key] = t[i];
            continue;
        }
        auto it = open.find(key);
        if (it == open.end())
            continue;
        noteList.push_back(Song::note(e));
        durations.push_back((t[i] - it->second) / 1e9);
        open.erase(it);
    }
}

// Main parse() method - WHERE SANITY GOES TO DIE
std::shared_ptr<Song> load_song(const std::filesystem::path& path, const LoadOptions& opt,
    std::atomic<int>* progress, const std::atomic<bool>* cancel) {
    if (is_note_sequence_file(path))
        return load_note_sequence(path, opt, progress, cancel);
    std::vector<uint8_t> data = read_file(path);
    const uint8_t* d = data.data();
    const size_t n = data.size();
    size_t pos = 0, end = n;

    if (n >= 12 && !std::memcmp(d, "RIFF", 4) && !std::memcmp(d + 8, "RMID", 4)) {
        bool found = false;
        for (size_t p = 12; p + 8 <= n;) {
            size_t clen = le32(d + p + 4);
            if (!std::memcmp(d + p, "data", 4)) {
                pos = p + 8;
                end = std::min(n, pos + clen);
                found = true;
                break;
            }
            p += 8 + clen + (clen & 1);
        }
        if (!found)
            throw std::runtime_error("Invalid MIDI file: RIFF file without MIDI data");
    }
    if (end - pos < 14 || std::memcmp(d + pos, "MThd", 4))
        throw std::runtime_error("Invalid MIDI file: Missing MThd header");
    const uint32_t hlen = be32(d + pos + 4);
    if (hlen < 6 || hlen > end - pos - 8)
        throw std::runtime_error("Invalid MIDI header length");

    auto song = std::make_shared<Song>();
    song->path = path;
    song->fileBytes = n;
    song->format = be16(d + pos + 8);
    const uint16_t division = be16(d + pos + 12);
    song->division = division;
    if (!division)
        throw std::runtime_error("Invalid MIDI time division: 0");
    const bool smpte = (division & 0x8000) != 0;
    double nsPerTick;
    if (smpte) {
        int fps = -static_cast<int8_t>(division >> 8);
        if ((fps != 24 && fps != 25 && fps != 29 && fps != 30) || !(division & 0xFF))
            throw std::runtime_error("Invalid SMPTE time division");
        nsPerTick = 1e9 / ((fps == 29 ? 29.97 : fps) * (division & 0xFF));
    }
    else {
        nsPerTick = 500000.0 * 1000.0 / division;
    }
    pos += 8 + hlen;

    std::vector<std::pair<size_t, size_t>> chunks;
    size_t trackBytes = 0;
    while (end - pos >= 8) {
        size_t clen = be32(d + pos + 4);
        size_t body = pos + 8;
        size_t avail = std::min(clen, end - body);
        if (!std::memcmp(d + pos, "MTrk", 4)) {
            chunks.push_back({ body, avail });
            trackBytes += avail;
        }
        if (clen > end - body)
            break;
        pos = body + clen;
    }
    if (chunks.empty())
        throw std::runtime_error("Invalid MIDI file: no tracks");

    const size_t nt = chunks.size();
    if (nt > kMaxTracks)
        throw std::runtime_error("Invalid MIDI file: too many tracks");
    song->tracks.resize(nt);
    std::vector<TrackChannels> channels(nt);
    std::vector<const ChannelTrack*> channelByTrack(nt);
    std::array<std::array<uint8_t, 16>, 256> programsByPort{};
    std::vector<Cursor> cur(nt);
    Meta meta;
    // will never be enough for the fucking rush e players
    song->t.reserve(trackBytes / 4);
    song->ev.reserve(trackBytes / 4);

    std::priority_queue<uint64_t, std::vector<uint64_t>, std::greater<uint64_t>> heap;
    for (size_t i = 0; i < nt; ++i) {
        cur[i].p = d + chunks[i].first;
        cur[i].e = cur[i].p + chunks[i].second;
        if (next(cur[i], song->tracks[i], channels[i], meta))
            heap.push((uint64_t(cur[i].tick) << 32) | i);
    }

    uint32_t baseTick = 0;
    double baseNs = 0.0;
    bool firstTempo = true;
    size_t consumed = 0, counter = 0;

    while (!heap.empty()) {
        const uint64_t top = heap.top();
        heap.pop();
        const uint32_t ti = static_cast<uint32_t>(top & 0xFFFFFFFF);
        Cursor& c = cur[ti];
        const double at = baseNs + static_cast<double>(c.tick - baseTick) * nsPerTick;

        if (c.status == 0xFF) {
            if (c.tempo && !smpte) {
                baseNs = at;
                baseTick = c.tick;
                nsPerTick = c.tempo * 1000.0 / division;
                song->tempos.emplace_back(std::llround(at), 60000000.0 / c.tempo);
                if (firstTempo) {
                    song->bpm = 60000000.0 / c.tempo;
                    firstTempo = false;
                }
                ++song->tempoChanges;
            }
        }
        else {
            const uint8_t type = c.status & 0xF0;
            const int ch = c.status & 0x0F;
            auto& programs = song->format == 2 ? c.programs : programsByPort[c.port];
            if (type == 0xC0) {
                programs[ch] = c.d1;
            }
            else {
                const uint32_t kind = type == 0xB0 ? Song::Pedal : (type == 0x90 && c.d2) ? Song::On : Song::Off;
                const int program = kind == Song::On ? programs[ch] : -1;
                const uint32_t track = channels[ti].route(*song, ti, ch, program, channelByTrack);
                song->t.push_back(std::llround(at));
                song->ev.push_back(Song::pack(kind, track, c.d1, c.d2));
                if (kind == Song::On) {
                    ++song->notes;
                    ++song->tracks[track].notes;
                }
            }
        }

        const uint8_t* before = c.p;
        if (next(c, song->tracks[ti], channels[ti], meta))
            heap.push((uint64_t(c.tick) << 32) | ti);
        consumed += static_cast<size_t>(c.p - before);
        if ((++counter & 0xFFFF) == 0) {
            if (cancel && cancel->load(std::memory_order_relaxed))
                return nullptr;
            if (progress)
                progress->store(static_cast<int>(consumed * 90 / std::max<size_t>(1, trackBytes)), std::memory_order_relaxed);
        }
    }
    data.clear();
    data.shrink_to_fit();

    if (song->tempoChanges)
        --song->tempoChanges;
    song->tsNum = meta.tsNum;
    song->tsDen = meta.tsDen;

    bool splitInstruments = false;
    for (size_t i = 0; i < nt; ++i) {
        SongTrack& original = song->tracks[i];
        if (original.name.empty())
            original.name = "Track " + std::to_string(i + 1);
        original.instrument = gm_name(0);
        const TrackChannels& source = channels[i];
        size_t noteParts = 0;
        for (const ChannelTrack& route : source.routes)
            for (const ProgramTrack& entry : route.programs)
                noteParts += song->tracks[entry.index].notes != 0;
        const bool labeledDrums = noteParts == 1 &&
            (has_drum_label(original.name) || has_drum_label(source.instrumentName));
        for (int ch = 0; ch < static_cast<int>(source.routes.size()); ++ch) {
            const auto& programs = source.routes[ch].programs;
            splitInstruments = splitInstruments || programs.size() > 1;
            for (const ProgramTrack& entry : programs) {
                SongTrack& info = song->tracks[entry.index];
                if (entry.index != i)
                    info.name = original.name;
                info.channel = ch;
                info.program = entry.program;
                const bool drumKit = ch == kDrumChannel || (labeledDrums && info.notes);
                info.instrument = drumKit ? "Drum Kit" : gm_name(std::max(0, entry.program));
                info.drums = opt.detectDrums && drumKit;
            }
        }
    }
    if (splitInstruments && !route_instrument_events(*song, channelByTrack, opt.pairing, cancel))
        return nullptr;
    if (!finalize_song(*song, opt, cancel))
        return nullptr;
    if (progress)
        progress->store(100, std::memory_order_relaxed);
    return song; // HERE'S YOUR MIDI FILE. I HOPE IT WAS WORTH THE TRAUMA
}
