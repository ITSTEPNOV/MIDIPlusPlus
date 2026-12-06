<div align="center">

![MIDI++ Logo](https://github.com/user-attachments/assets/07ee6238-43bc-4080-8514-84848d499851 "MIDI++ Logo")

# MIDI++

[English](../../README.md) · [简体中文](README.zh-Hans.md) · [हिन्दी](README.hi.md) · [Español](README.es.md) · [العربية](README.ar.md) · [Français](README.fr.md) · [বাংলা](README.bn.md) · [Português](README.pt.md) · **Bahasa Indonesia** · [اردو](README.ur.md) · [Русский](README.ru.md)

[![Stars](https://img.shields.io/github/stars/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/stargazers)
[![Issues](https://img.shields.io/github/issues/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/issues)
[![Download](https://img.shields.io/github/v/release/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github&label=Download&color=brightgreen)](https://github.com/Zephkek/MIDIPlusPlus/releases/latest)
[![Users Love Us](https://img.shields.io/badge/SourceForge-Users%20Love%20Us-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)
[![Rising Star](https://img.shields.io/badge/SourceForge-Rising%20Star-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)

**MIDI++** memainkan berkas MIDI dan meneruskan permainan dari papan tuts MIDI ke piano Roblox serta aplikasi lain yang menerima input keyboard.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../fork-window-dark.png">
  <img src="../fork-window-light.png" alt="MIDI++" width="651">
</picture>
</div>

MIDI++ awalnya dikembangkan oleh Zeph (Zephkek). Saya membuat fork ini untuk meneruskan karyanya. [Proyek MIDI++ asli](https://github.com/Zephkek/MIDIPlusPlus)

## Fitur
- **Setiap nada dimainkan.** Tombol yang tertahan dilepas sebelum ditekan lagi. Jika dua nada memakai tombol yang sama (`t` dan `T`), keduanya tetap dimainkan meskipun berada dalam satu akor. Nada yang lebih panjang tetap ditahan.
- **Latensi rendah.** Thread pemutaran real-time memakai timer resolusi tinggi dan satu panggilan `SendInput` per akor. Nada baru dikirim lebih dulu.
- **Input MIDI di tingkat kernel** menggunakan KSMidi, dengan WinMM sebagai cadangan.
- **Black MIDI.** Lima juta nada dimuat dalam sekitar setengah detik dan dimainkan sesuai jadwal.
- **Hanya jendela game.** Saat beralih ke aplikasi lain, semua tombol dilepas dan lagu dijeda. Klik pada MIDI++ membiarkan pemutaran berlanjut.
- **Output.** Keys (posisi tombol keyboard AS untuk Roblox), Typed (tata letak keyboard Anda), dan MidiConnect.
- **Tempo, tonalitas, kurva dinamika, gaya bermain, mute dan solo per trek, serta tema terang dan gelap.**
- **Transposisi otomatis.** Mendeteksi tonalitas lagu dan menyesuaikan piano di dalam game agar lebih banyak nada bisa dimainkan dengan tombol biasa, sambil mempertahankan tinggi nadanya. Aktifkan `AUTO_TRANSPOSE.ENABLED` di `config.json`.

## Panduan singkat
1. Unduh rilis terbaru, ekstrak arsipnya, lalu jalankan `MIDI++.exe`.
2. Taruh berkas `.mid` di folder `midi` dan pilih lagu.
3. Klik jendela game dan tekan **F1**, atau tekan **Play**.

**F1** memutar atau menjeda, **F2** mundur 10 detik, **F3** maju 10 detik, dan **F4** menghentikan pemutaran sekaligus melepas semua tombol. Jika game berjalan sebagai administrator, jalankan MIDI++ dengan izin yang sama.

## Gaya bermain

Klik **Style…**, pilih **Original**, **Beginner**, **Intermediate**, **Maestro**, **Superman**, atau **Manual**, lalu klik **Apply**. Pratinjau dan pemutaran ke game memakai MIDI olahan yang sama. **Stagger chords** aktif secara bawaan di semua gaya. Matikan di Original untuk mempertahankan waktu nada yang tepat. Superman mempertahankan tinggi nada, dinamika, dan tempo partitur. Beginner menambahkan jeda ragu singkat dan dapat melewatkan nada tengah dalam akor atau pengulangan cepat. Manual menyediakan kontrol waktu, nada yang dilewatkan, dan jeda. Lagu dimuat ulang dengan posisi yang sama. Input MIDI langsung tetap berfungsi seperti biasa.

## Konfigurasi

`config.json` berada di samping `MIDI++.exe`. `KEY_MAPPINGS` menerima karakter keyboard AS, termasuk tanda baca, kombinasi seperti `ctrl+q`, dan nama tombol seperti `VK_SPACE`. Pilihan `MIDI_SETTINGS.LIVE_WAIT_MODE` adalah `BLOCK` (bawaan), `SPIN_THEN_BLOCK`, dan `SPIN`. Jika nilai tidak dapat dibaca, nilai bawaan digunakan dan dicatat di log.

## Memainkan nada dari model

Simpan keluaran model sebagai `name.notes.json` di folder `midi` lalu klik **Refresh**. Pilih trek dan klik **Preview audio** untuk mendengarkan, atau **Load** lalu **Play** untuk mengirim nada ke game. MIDI++ membaca peristiwa nada langsung dan menggunakan gaya yang dipilih untuk kedua output.

```json
{
  "version": 1,
  "bpm": 120,
  "notes": [
    { "start_ms": 0, "duration_ms": 300, "note": 62, "velocity": 90 },
    { "start_ms": 0, "duration_ms": 280, "note": 65, "velocity": 78 },
    { "start_ms": 350, "duration_ms": 240, "note": 69, "velocity": 84 }
  ]
}
```

Gunakan milidetik dalam bilangan bulat, nomor nada MIDI 0–127, dan nilai dinamika 1–127. Untuk piano 88 tuts, gunakan 21–108. Beri nada dalam satu akor waktu mulai yang sama. Hindari tumpang tindih nada dengan tinggi yang sama jika dipetakan ke satu tuts. Kolom opsional `bpm` bernilai 120 secara bawaan dan memberikan acuan tempo untuk gaya bermain.

Coba [Midnight Lantern](../examples/Midnight%20Lantern.notes.json), komposisi asli sepanjang delapan birama.

## Demo

[Latensi rendah](https://github.com/user-attachments/assets/3b567203-da44-4a30-969d-6831ef1c6067) · [Pemetaan ulang tombol](https://github.com/user-attachments/assets/f5f9809a-259f-46b8-8ee2-dbd527d0baef)

## Kompilasi

Gunakan Windows 10/11 dan Visual Studio 2022 atau yang lebih baru dengan perangkat pengembangan desktop C++. Buka `MIDI++.sln` dan kompilasi `Release x64`. Berkas EXE ada di `x64/Release`. Di Visual Studio 2026, terima pembaruan toolset atau jalankan `msbuild MIDI++.sln -p:Configuration=Release -p:Platform=x64 -p:PlatformToolset=v145`.

## Rencana

- **Impor audio ke MIDI.** Uji [NeuralNote](https://github.com/DamRsn/NeuralNote) dengan rekaman yang dirender dari MIDI yang diketahui untuk membandingkan bagian instrumen, waktu nada, dan pukulan drum. Mulai dengan mendengarkan MIDI hasil ekspor. Jika hasilnya sesuai, uji [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) sebagai mesin lokal. Bobot model MuScriptor berlisensi CC BY-NC 4.0.

## Terima kasih

Terima kasih kepada **Gene** dan komunitas MIDI++ atas masukan serta dukungannya. Input langsung memakai [KSMidi](https://github.com/Zephkek/KSMidi) (MIT).

## Lisensi

GPL-3.0. Lihat [LICENSE](../../LICENSE).
