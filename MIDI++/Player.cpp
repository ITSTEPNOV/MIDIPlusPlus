#include "Player.hpp"
#include <avrt.h>
#include <timeapi.h>
#include <algorithm>
#include <vector>

#pragma comment(lib, "avrt.lib")
#pragma comment(lib, "winmm.lib")

Player* g_player = nullptr;

namespace {
    void name_thread(const wchar_t* name) {
        using Fn = HRESULT(WINAPI*)(HANDLE, PCWSTR);
        if (HMODULE k = GetModuleHandleW(L"kernel32.dll"))
            if (auto fn = reinterpret_cast<Fn>(GetProcAddress(k, "SetThreadDescription")))
                fn(GetCurrentThread(), name);
    }
}

Player::Player() {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    freq_ = f.QuadPart;
    for (auto& e : enabled_)
        e.store(1, std::memory_order_relaxed);
    wake_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
}

Player::~Player() {
    shutdown();
    if (wake_)
        CloseHandle(wake_);
}

void Player::start(HWND notify, UINT message) {
    notify_ = notify;
    message_ = message;
    if (!thread_.joinable())
        thread_ = std::thread(&Player::run, this);
}

void Player::shutdown() {
    if (!thread_.joinable())
        return;
    quit_.store(true);
    bump();
    thread_.join();
}

int64_t Player::now() const {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

int64_t Player::pos_at(const State& s, int64_t qpc) const {
    if (!s.playing)
        return s.pos;
    return s.pos + static_cast<int64_t>(static_cast<double>(qpc - s.qpc) * s.speed * 1e9 / static_cast<double>(freq_));
}

int Player::effective_batch(const State& s) {
    if (s.mode == out::Mode::Preview)
        return 0;
    if (s.batchMs >= 0)
        return s.batchMs;
    return s.song && s.song->peakNotesPerSec >= 2000.0 ? 4 : 0;
}

void Player::bump() {
    gen_.fetch_add(1, std::memory_order_acq_rel);
    SetEvent(wake_);
}

void Player::load(std::shared_ptr<const Song> song, int64_t at) {
    const size_t count = song ? song->tracks.size() : 0;
    std::shared_ptr<out::Activity[]> live = count ? std::make_shared<out::Activity[]>(count) : nullptr;
    std::lock_guard l(mu_);
    st_.live = std::move(live);
    st_.liveCount = count;
    st_.song = std::move(song);
    st_.cue.reset();
    st_.softPause = false;
    st_.pos = at;
    st_.qpc = now();
    st_.playing = false;
    st_.reseek = true;
    st_.transpose = 0;
    for (size_t i = 0; i < enabled_.size(); ++i) {
        const bool enabled = i >= count || !st_.song->tracks[i].drums;
        enabled_[i].store(enabled ? 1 : 0, std::memory_order_relaxed);
    }
    bump();
}

std::shared_ptr<const Song> Player::song() const {
    std::lock_guard l(mu_);
    return st_.song;
}

void Player::play() {
    std::lock_guard l(mu_);
    if (!st_.song || st_.playing)
        return;
    st_.cue.reset();
    st_.softPause = false;
    if (st_.pos >= st_.song->length)
        st_.pos = 0;
    if (st_.pos <= 0) {
        st_.pos = -kLead;
        st_.restart = true;
    }
    st_.qpc = now();
    st_.playing = true;
    st_.reseek = true;
    bump();
}

bool Player::play_cue(SongCue kind) {
    std::shared_ptr<const Song> source;
    int64_t at;
    {
        std::lock_guard l(mu_);
        if (!st_.song || (kind == SongCue::Repeat && st_.playing))
            return false;
        source = st_.song;
        at = pos_at(st_, now());
    }
    std::vector<bool> enabled(source->tracks.size());
    for (size_t i = 0; i < enabled.size(); ++i)
        enabled[i] = enabled_[i].load(std::memory_order_relaxed) != 0;
    auto cue = make_song_cue(*source, kind, at, enabled);
    if (!cue)
        return false;
    std::lock_guard l(mu_);
    if (st_.song != source || (kind == SongCue::Repeat && st_.playing))
        return false;
    const int64_t q = now();
    st_.pos = pos_at(st_, q);
    st_.playing = false;
    st_.cue = std::move(cue);
    st_.softPause = false;
    st_.cuePos = -kLead;
    st_.qpc = q;
    st_.reseek = true;
    bump();
    return true;
}

bool Player::cue_playing() const {
    std::lock_guard l(mu_);
    return st_.cue != nullptr;
}

void Player::pause(bool letNotesRelease) {
    std::lock_guard l(mu_);
    if (!st_.playing && !st_.cue && (letNotesRelease || !st_.softPause))
        return;
    st_.softPause = letNotesRelease && st_.playing;
    st_.release |= !st_.softPause;
    st_.cue.reset();
    st_.pos = pos_at(st_, now());
    st_.playing = false;
    bump();
}

bool Player::playing() const {
    std::lock_guard l(mu_);
    return st_.playing;
}

void Player::seek(int64_t ns) {
    std::lock_guard l(mu_);
    if (!st_.song)
        return;
    st_.cue.reset();
    st_.softPause = false;
    st_.pos = std::clamp<int64_t>(ns, 0, st_.song->length);
    st_.qpc = now();
    st_.reseek = true;
    bump();
}

void Player::skip(int64_t deltaNs) {
    std::lock_guard l(mu_);
    if (!st_.song)
        return;
    st_.cue.reset();
    st_.softPause = false;
    int64_t q = now();
    st_.pos = std::clamp<int64_t>(pos_at(st_, q) + deltaNs, 0, st_.song->length);
    st_.qpc = q;
    st_.reseek = true;
    bump();
}

void Player::restart() {
    std::lock_guard l(mu_);
    if (!st_.song)
        return;
    st_.cue.reset();
    st_.softPause = false;
    st_.pos = -kLead;
    st_.qpc = now();
    st_.playing = true;
    st_.reseek = true;
    st_.restart = true;
    bump();
}

void Player::recalibrate() {
    std::lock_guard l(mu_);
    st_.restart = true;
    bump();
}

void Player::set_speed(double speed) {
    std::lock_guard l(mu_);
    int64_t q = now();
    if (st_.cue)
        st_.cuePos += static_cast<int64_t>(static_cast<double>(q - st_.qpc) * st_.speed * 1e9 / static_cast<double>(freq_));
    st_.pos = pos_at(st_, q);
    st_.qpc = q;
    st_.speed = std::clamp(speed, 0.1, 4.0);
    bump();
}

double Player::speed() const {
    std::lock_guard l(mu_);
    return st_.speed;
}

int64_t Player::position() const {
    std::lock_guard l(mu_);
    return pos_at(st_, now());
}

void Player::set_track_enabled(size_t track, bool on) {
    if (track < enabled_.size())
        enabled_[track].store(on ? 1 : 0, std::memory_order_relaxed);
}

void Player::set_output(out::Mode mode) {
    std::lock_guard l(mu_);
    if (st_.mode == mode)
        return;
    st_.cue.reset();
    st_.softPause = false;
    st_.mode = mode;
    bump();
}

out::Mode Player::output() const {
    std::lock_guard l(mu_);
    return st_.mode;
}

void Player::set_preview_volume(int percent) {
    std::lock_guard l(mu_);
    percent = std::clamp(percent, 0, midi::UISettings::maxPreviewVolume);
    if (st_.previewVolume == percent)
        return;
    st_.previewVolume = percent;
    bump();
}

void Player::set_batching(int ms) {
    std::lock_guard l(mu_);
    st_.batchMs = ms;
    bump();
}

int Player::batching() const {
    std::lock_guard l(mu_);
    return effective_batch(st_);
}

void Player::set_loop(int mode, int64_t a, int64_t b) {
    std::lock_guard l(mu_);
    st_.loop = mode == 2 && b > a ? 2 : mode == 1 ? 1 : 0;
    st_.loopA = std::max<int64_t>(0, a);
    st_.loopB = b;
    bump();
}

void Player::transpose(int steps) {
    std::lock_guard l(mu_);
    st_.transpose = steps;
    bump();
}

void Player::set_key(int semitones) {
    std::lock_guard l(mu_);
    st_.key = std::clamp(semitones, -48, 48);
    bump();
}

int Player::key() const {
    std::lock_guard l(mu_);
    return st_.key;
}

Player::Tracks Player::tracks() const {
    std::lock_guard l(mu_);
    return { st_.live, st_.liveCount };
}

void Player::release() {
    std::lock_guard l(mu_);
    st_.release = true;
    bump();
}

bool Player::wait_until(int64_t target, uint64_t seen) {
    for (;;) {
        int64_t t0 = now();
        int64_t rem = target - t0;
        if (rem <= 0)
            return true;
        if (gen_.load(std::memory_order_relaxed) != seen)
            return false;
        if (rem > margin_) {
            int64_t sleep = rem - margin_;
            LARGE_INTEGER due;
            due.QuadPart = -std::max<int64_t>(1, sleep * 10'000'000 / freq_);
            SetWaitableTimerEx(timer_, &due, 0, nullptr, nullptr, nullptr, 0);
            HANDLE hs[2] = { wake_, timer_ };
            DWORD r = WaitForMultipleObjects(2, hs, FALSE, INFINITE);
            if (r != WAIT_OBJECT_0 + 1) {
                CancelWaitableTimer(timer_);
                return false;
            }
            int64_t late = now() - (t0 + sleep);
            est_ = late > est_ ? late : est_ - (est_ - late) / 64;
            margin_ = std::clamp(est_ + freq_ * 150 / 1'000'000, minMargin_, maxMargin_);
            continue;
        }
        while (now() < target) {
            if (gen_.load(std::memory_order_relaxed) != seen)
                return false;
            YieldProcessor();
        }
        return true;
    }
}

void Player::run() {
    name_thread(L"MIDI++ playback");
    DWORD task = 0;
    HANDLE av = AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
    if (av)
        AvSetMmThreadPriority(av, AVRT_PRIORITY_HIGH);
    else
        SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);

    timer_ = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    const bool coarse = !timer_;
    if (coarse) {
        timer_ = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        timeBeginPeriod(1);
    }
    const int64_t us = freq_ / 1'000'000 ? freq_ / 1'000'000 : 1;
    minMargin_ = (coarse ? 2000 : 300) * us;
    maxMargin_ = (coarse ? 16000 : 2000) * us;
    est_ = (coarse ? 2000 : 850) * us;
    margin_ = std::clamp(est_ + 150 * us, minMargin_, maxMargin_);

    std::shared_ptr<const Song> song;
    std::shared_ptr<out::Activity[]> live;
    size_t liveCount = 0;
    std::vector<uint8_t> held;
    std::array<std::vector<uint8_t>, 2> pedals;
    std::array<std::vector<uint32_t>, 2> pressed;
    std::array<int, 2> pedalOut{};
    std::array<uint32_t, 128> counts{};
    uint64_t bits[2] = {};
    size_t idx = 0;
    State s;
    uint64_t seen = 0;
    out::Mode mode = out::Mode::Keys;
    int64_t gap = 0;
    int64_t lastBatch = 0;

    auto publish = [&]() {
        mask_[0].store(bits[0], std::memory_order_relaxed);
        mask_[1].store(bits[1], std::memory_order_relaxed);
    };
    auto strike = [&](input::Batch& b, out::Sink& sk, size_t i, uint32_t hold) {
        const uint32_t e = song->ev[i];
        const int tr = Song::track(e);
        const int note = Song::note(e);
        if (!enabled_[tr].load(std::memory_order_relaxed))
            return false;
        uint8_t& h = held[static_cast<size_t>(tr) * 128 + note];
        if (h == 255)
            return false;
        ++h;
        const int k = note + s.key;
        if (k < 0 || k > 127)
            return true;
        const uint32_t vel = static_cast<uint32_t>(Song::vel(e));
        sk.on(b, 0, k, static_cast<int>(vel), hold);
        hits_[k].store((((hits_[k].load(std::memory_order_relaxed) >> 8) + 1) << 8) | vel, std::memory_order_relaxed);
        if (counts[k]++ == 0)
            bits[k >> 6] |= 1ull << (k & 63);
        if (static_cast<size_t>(tr) < liveCount) {
            out::Activity& a = live[static_cast<size_t>(tr)];
            a.hit.store((((a.hit.load(std::memory_order_relaxed) >> 8) + 1) << 8) | vel, std::memory_order_relaxed);
            if (h == 1)
                a.mask[k >> 6].fetch_or(1ull << (k & 63), std::memory_order_relaxed);
        }
        return true;
    };
    auto set_pedal = [&](int w, int tr, uint8_t v) {
        uint8_t& old = pedals[w][static_cast<size_t>(tr)];
        if (!old && v)
            pressed[w].push_back(static_cast<uint32_t>(tr));
        else if (old && !v)
            pressed[w].erase(std::find(pressed[w].begin(), pressed[w].end(), static_cast<uint32_t>(tr)));
        old = v;
        int m = 0;
        for (uint32_t t : pressed[w])
            if (enabled_[t].load(std::memory_order_relaxed))
                m = std::max<int>(m, pedals[w][t]);
        return m;
    };
    auto restore = [&]() {
        for (int w = 0; w < 2; ++w) {
            std::fill(pedals[w].begin(), pedals[w].end(), uint8_t{ 0 });
            pressed[w].clear();
            pedalOut[w] = 0;
        }
        for (uint32_t j : song->pedals) {
            if (j >= idx)
                break;
            const uint32_t e = song->ev[j];
            const int w = Song::note(e) == 66;
            pedalOut[w] = set_pedal(w, Song::track(e), static_cast<uint8_t>(Song::vel(e)));
        }
        input::Batch b;
        out::Sink& sk = out::sink(mode);
        const int64_t at = std::max<int64_t>(0, pos_at(s, now()));
        if (!song->len.empty() && idx) {
            size_t j = song->index_at(at - 20'000'000'000);
            for (; j < idx; ++j) {
                if (Song::kind(song->ev[j]) != Song::On)
                    continue;
                const int64_t left = song->t[j] + static_cast<int64_t>(song->len[j]) * 1'000'000 - at;
                if (left >= 30'000'000)
                    strike(b, sk, j, static_cast<uint32_t>(left / 1'000'000));
            }
        }
        sk.resume(b, pedalOut[0], pedalOut[1]);
        sk.commit(b);
        publish();
    };
    auto jump = [&](int64_t to) {
        std::lock_guard l(mu_);
        if (gen_.load() != seen)
            return;
        st_.pos = to;
        st_.qpc = now();
        st_.reseek = true;
        gen_.fetch_add(1);
    };
    auto silence = [&](bool reset = true) {
        if (reset) {
            input::Batch b;
            out::sink(mode).reset(b);
        }
        std::fill(held.begin(), held.end(), uint8_t{ 0 });
        counts.fill(0);
        bits[0] = bits[1] = 0;
        publish();
        for (size_t i = 0; i < liveCount; ++i) {
            live[i].mask[0].store(0, std::memory_order_relaxed);
            live[i].mask[1].store(0, std::memory_order_relaxed);
        }
    };
    auto lift_keys = [&]() {
        std::vector<int> notes;
        notes.reserve(counts.size());
        for (int k = 0; k < static_cast<int>(counts.size()); ++k)
            if (counts[k])
                notes.push_back(k);
        auto interrupted = [&]() {
            return quit_.load(std::memory_order_relaxed) || gen_.load(std::memory_order_relaxed) != seen;
        };
        out::Sink& sk = out::sink(mode);
        if (pedalOut[0] || pedalOut[1]) {
            input::Batch b;
            if (interrupted())
                return false;
            if (pedalOut[0])
                sk.pedal(b, 0);
            if (pedalOut[1])
                sk.sostenuto(b, 0);
            sk.commit(b);
        }
        const int64_t start = now();
        const int64_t spanMs = std::min<int64_t>(125, 15 * static_cast<int64_t>(notes.size()) + 4);
        for (size_t i = 0; i < notes.size(); ++i) {
            const double progress = notes.size() == 1 ? 0.0 : static_cast<double>(i) / (notes.size() - 1);
            const auto delay = static_cast<int64_t>(freq_ * spanMs / 1000 * progress * (0.75 + 0.25 * progress));
            if (!wait_until(start + delay, seen))
                return false;
            const int k = notes[i];
            {
                input::Batch b;
                if (interrupted())
                    return false;
                for (uint32_t count = counts[k]; count; --count)
                    sk.off(b, 0, k);
                sk.commit(b);
            }
            counts[k] = 0;
            const uint64_t bit = 1ull << (k & 63);
            bits[k >> 6] &= ~bit;
            publish();
            for (size_t track = 0; track < liveCount; ++track)
                live[track].mask[k >> 6].fetch_and(~bit, std::memory_order_relaxed);
        }
        return true;
    };

    while (!quit_.load(std::memory_order_acquire)) {
        uint64_t g = gen_.load(std::memory_order_acquire);
        if (g != seen) {
            State c;
            {
                std::lock_guard l(mu_);
                g = gen_.load(std::memory_order_acquire);
                c = st_;
                st_.reseek = false;
                st_.release = false;
                if (st_.playing)
                    st_.restart = false;
                st_.transpose = 0;
            }
            if (c.cue) {
                c.song = c.cue;
                c.pos = c.cuePos;
                c.playing = true;
                c.restart = false;
                c.transpose = 0;
                c.loop = 0;
                c.batchMs = 0;
            }
            seen = g;
            const bool fresh = c.song != song;
            const bool hush = fresh || c.mode != mode || c.release || c.reseek || c.key != s.key || (s.playing && !c.playing);
            if (hush) {
                const bool softPause = c.softPause && s.playing && !c.playing && !fresh &&
                    c.mode == mode && c.key == s.key && !c.release && !c.reseek;
                const bool released = softPause && lift_keys();
                silence(!released || mode != out::Mode::Preview);
            }
            mode = c.mode;
            if (fresh) {
                song = c.song;
                live = c.live;
                liveCount = c.liveCount;
                held.assign(song ? song->tracks.size() * 128 : 0, 0);
                for (int w = 0; w < 2; ++w) {
                    pedals[w].assign(song ? song->tracks.size() : 0, 0);
                    pressed[w].clear();
                }
                idx = 0;
            }
            if (mode == out::Mode::Preview && (hush || c.previewVolume != s.previewVolume))
                out::set_preview_volume(c.previewVolume);
            s = c;
            gap = effective_batch(s) * freq_ / 1000;
            if (c.restart && c.playing && song) {
                input::Batch b;
                out::sink(mode).restart(b);
            }
            if (c.transpose && song && mode != out::Mode::Preview) {
                const auto& at = midi::Config::getInstance().auto_transpose;
                input::Stroke key = input::stroke_for_vk(input::parse_vk(c.transpose > 0 ? at.TRANSPOSE_UP_KEY : at.TRANSPOSE_DOWN_KEY));
                for (int i = 0, n = std::abs(c.transpose); i < n && key; ++i) {
                    // sleep before arrowsend to fix off-by-1 error
                    Sleep(50);
                    input::Batch b;
                    b.tap(key);
                }
                std::lock_guard l(mu_);
                if (gen_.load() == seen && st_.playing) {
                    st_.qpc = now();
                    s.qpc = st_.qpc;
                }
            }
            if (song && (c.reseek || fresh))
                idx = song->index_at(pos_at(s, now()));
            if (hush && song && s.playing)
                restore();
            continue;
        }

        if (!song || !s.playing) {
            WaitForSingleObject(wake_, INFINITE);
            continue;
        }

        const auto& times = song->t;
        const auto& evs = song->ev;
        const size_t n = times.size();
        if (idx >= n && s.loop) {
            jump(s.loop == 2 ? s.loopA : 0);
            continue;
        }
        if (idx >= n) {
            silence();
            bool ended = false;
            {
                std::lock_guard l(mu_);
                if (gen_.load() == seen) {
                    if (s.cue)
                        st_.cue.reset();
                    else {
                        st_.pos = song->length;
                        st_.playing = false;
                    }
                    gen_.fetch_add(1);
                    ended = true;
                }
            }
            if (ended && notify_)
                PostMessageW(notify_, message_, s.cue ? CueEnded : Ended, static_cast<LPARAM>(mode));
            continue;
        }

        if (s.loop == 2 && times[idx] >= s.loopB) {
            const int64_t end = s.qpc + static_cast<int64_t>(static_cast<double>(s.loopB - s.pos) / s.speed * static_cast<double>(freq_) / 1e9);
            if (wait_until(end, seen))
                jump(s.loopA);
            continue;
        }
        int64_t target = s.qpc + static_cast<int64_t>(static_cast<double>(times[idx] - s.pos) / s.speed * static_cast<double>(freq_) / 1e9);
        const int64_t due = target;
        if (gap && lastBatch)
            target = std::max(target, lastBatch + gap);
        if (!wait_until(target, seen))
            continue;

        const int64_t q = now();
        const int64_t p = pos_at(s, q);
        size_t end = idx;
        while (end < n && times[end] <= p)
            ++end;
        uint64_t played = 0;
        {
            input::Batch b;
            b.origin(due);
            out::Sink& sk = out::sink(mode);
            for (size_t i = idx; i < end; ++i) {
                const uint32_t e = evs[i];
                const uint32_t kind = Song::kind(e);
                const int tr = Song::track(e);
                const int note = Song::note(e);
                if (kind == Song::On) {
                    if (strike(b, sk, i, i < song->len.size() ? song->len[i] : 0))
                        ++played;
                }
                else if (kind == Song::Off) {
                    uint8_t& h = held[static_cast<size_t>(tr) * 128 + note];
                    if (!h)
                        continue;
                    --h;
                    const int k = note + s.key;
                    if (k < 0 || k > 127)
                        continue;
                    sk.off(b, 0, k);
                    if (--counts[k] == 0)
                        bits[k >> 6] &= ~(1ull << (k & 63));
                    if (!h && static_cast<size_t>(tr) < liveCount)
                        live[static_cast<size_t>(tr)].mask[k >> 6].fetch_and(~(1ull << (k & 63)), std::memory_order_relaxed);
                }
                else if (kind == Song::Expression) {
                    sk.expression(b, Song::vel(e));
                }
                else if (static_cast<size_t>(tr) < pedals[0].size()) {
                    const int w = note == 66;
                    const int m = set_pedal(w, tr, static_cast<uint8_t>(Song::vel(e)));
                    if (m != pedalOut[w]) {
                        pedalOut[w] = m;
                        if (w)
                            sk.sostenuto(b, m);
                        else
                            sk.pedal(b, m);
                    }
                }
            }
            sk.commit(b);
        }
        idx = end;
        lastBatch = q;
        publish();
        notes_.fetch_add(played, std::memory_order_relaxed);
        while (mode != out::Mode::Preview && !input::wait_room(10) &&
            gen_.load(std::memory_order_relaxed) == seen && !quit_.load(std::memory_order_relaxed)) {
        }
    }

    silence();
    if (coarse)
        timeEndPeriod(1);
    CloseHandle(timer_);
    timer_ = nullptr;
    if (av)
        AvRevertMmThreadCharacteristics(av);
}
