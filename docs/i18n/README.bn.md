<div align="center">

![MIDI++ Logo](https://github.com/user-attachments/assets/07ee6238-43bc-4080-8514-84848d499851 "MIDI++ Logo")

# MIDI++

[English](../../README.md) · [简体中文](README.zh-Hans.md) · [हिन्दी](README.hi.md) · [Español](README.es.md) · [العربية](README.ar.md) · [Français](README.fr.md) · **বাংলা** · [Português](README.pt.md) · [Bahasa Indonesia](README.id.md) · [اردو](README.ur.md) · [Русский](README.ru.md)

[![Stars](https://img.shields.io/github/stars/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/stargazers)
[![Issues](https://img.shields.io/github/issues/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/issues)
[![Download](https://img.shields.io/github/v/release/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github&label=Download&color=brightgreen)](https://github.com/Zephkek/MIDIPlusPlus/releases/latest)
[![Users Love Us](https://img.shields.io/badge/SourceForge-Users%20Love%20Us-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)
[![Rising Star](https://img.shields.io/badge/SourceForge-Rising%20Star-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)

**MIDI++** ফাইল বা MIDI কিবোর্ডের নোট Roblox-এর ভার্চুয়াল পিয়ানো এবং কিবোর্ড ইনপুট গ্রহণকারী অন্যান্য অ্যাপে বাজায়।

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../fork-window-dark.png">
  <img src="../fork-window-light.png" alt="MIDI++" width="651">
</picture>
</div>

মূল MIDI++ তৈরি করেছেন Zeph (Zephkek)। তাঁর কাজ এগিয়ে নিতে আমি এই ফর্কটি তৈরি করেছি। [মূল MIDI++ প্রকল্প](https://github.com/Zephkek/MIDIPlusPlus)

## সুবিধা
- **প্রতিটি নোট বাজে।** চেপে রাখা কী আবার চাপার আগে ছেড়ে দেওয়া হয়। একই কী ব্যবহার করা নোট (`t` ও `T`) একই কর্ডেও বাজে, আর দীর্ঘ নোটটি বেশি সময় ধরে থাকে।
- **কম বিলম্ব।** রিয়েল-টাইম প্লেব্যাক থ্রেড উচ্চ-নির্ভুল টাইমার ব্যবহার করে। প্রতি কর্ডে একবার `SendInput` ডাকা হয়, আর নতুন নোট আগে পাঠানো হয়।
- **কার্নেল-স্তরের MIDI ইনপুট** KSMidi দিয়ে চলে, বিকল্প হিসেবে আছে WinMM।
- **Black MIDI।** প্রায় আধা সেকেন্ডে ৫০ লক্ষ নোট লোড হয় এবং ঠিক সময়ে বাজে।
- **শুধু গেমের উইন্ডো।** অন্য অ্যাপে গেলে সব কী ছেড়ে দিয়ে গান বিরতিতে যায়। MIDI++-এ ক্লিক করলে প্লেব্যাক চলতে থাকে।
- **আউটপুট।** Keys (Roblox-এর জন্য মার্কিন কিবোর্ডের অবস্থান), Typed (আপনার কিবোর্ড লেআউট) ও MidiConnect।
- **টেম্পো, সুরের কী, ভেলোসিটি কার্ভ, বাজানোর ধরন, ট্র্যাকভিত্তিক মিউট ও সোলো, এবং হালকা ও গাঢ় থিম।**
- **স্বয়ংক্রিয় ট্রান্সপোজ।** গানের কী চিনে গেমের পিয়ানো সামঞ্জস্য করে, যাতে পিচ বজায় রেখেও আরও বেশি নোট সাধারণ কী দিয়ে বাজানো যায়। `config.json` ফাইলে `AUTO_TRANSPOSE.ENABLED` চালু করুন।

## দ্রুত শুরু
1. সর্বশেষ রিলিজ ডাউনলোড করে আনজিপ করুন, তারপর `MIDI++.exe` চালান।
2. `.mid` ফাইল `midi` ফোল্ডারে রেখে একটি গান বেছে নিন।
3. গেমের উইন্ডোতে ক্লিক করে **F1** চাপুন, অথবা **Play** চাপুন।

**F1** বাজানো শুরু বা বিরতি দেয়, **F2** ১০ সেকেন্ড পিছিয়ে যায়, **F3** ১০ সেকেন্ড এগিয়ে যায়, আর **F4** বাজানো থামিয়ে সব কী ছেড়ে দেয়। গেমটি অ্যাডমিনিস্ট্রেটর হিসেবে চললে MIDI++-ও একই অনুমতি দিয়ে চালান।

## বাজানোর ধরন

**Style…** থেকে **Original**, **Beginner**, **Intermediate**, **Maestro**, **Superman** বা **Manual** বেছে নিয়ে **Apply** চাপুন। প্রিভিউ ও গেমে একই প্রক্রিয়াজাত MIDI বাজে। সব ধরনেই **Stagger chords** চালু থাকে। আসল টাইমিং ঠিক রাখতে Original-এ এটি বন্ধ করুন। Superman পিচ, ভেলোসিটি ও টেম্পো বজায় রাখে। Beginner ছোটখাটো দ্বিধা যোগ করে এবং চাইলে কর্ডের মাঝের নোট বা দ্রুত পুনরাবৃত্তি বাদ দেয়। Manual-এ সময়, বাদ দেওয়া নোট ও বিরতি নিয়ন্ত্রণ করা যায়। গান পুনরায় লোড হলে অবস্থান বজায় থাকে। লাইভ MIDI ইনপুট আগের মতোই কাজ করে।

## কনফিগারেশন

`config.json` ফাইলটি `MIDI++.exe`-এর পাশেই থাকে। `KEY_MAPPINGS` মার্কিন কিবোর্ডের অক্ষর ও বিরামচিহ্ন, `ctrl+q`-এর মতো সমন্বয় এবং `VK_SPACE`-এর মতো নাম গ্রহণ করে। `MIDI_SETTINGS.LIVE_WAIT_MODE` হতে পারে `BLOCK` (ডিফল্ট), `SPIN_THEN_BLOCK` বা `SPIN`। কোনো মান পড়া না গেলে ডিফল্ট মান নেওয়া হয় এবং ঘটনাটি লগে লেখা হয়।

## মডেলের নোট বাজানো

মডেলের আউটপুট `name.notes.json` নামে `midi` ফোল্ডারে রেখে **Refresh** চাপুন। শুনতে ট্র্যাক বেছে **Preview audio** চাপুন। গেমে পাঠাতে **Load**, তারপর **Play** চাপুন। MIDI++ সরাসরি নোট ইভেন্ট পড়ে এবং দুই আউটপুটেই নির্বাচিত ধরন ব্যবহার করে।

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

সময় পূর্ণ মিলিসেকেন্ডে দিন। MIDI নোটের নম্বর ০–১২৭ এবং ভেলোসিটি ১–১২৭। ৮৮-কী পিয়ানোর জন্য ২১–১০৮ ব্যবহার করুন। কর্ডের নোটগুলোর শুরুর সময় একই রাখুন। একই কীতে একই পিচের নোট যেন একে অপরকে ঢেকে না ফেলে। ঐচ্ছিক `bpm`-এর ডিফল্ট ১২০, যা ধরনটির জন্য টেম্পোর মানদণ্ড দেয়।

আটটি মেজারের মৌলিক সুর [Midnight Lantern](../examples/Midnight%20Lantern.notes.json) চেষ্টা করুন।

## ডেমো

[কম বিলম্ব](https://github.com/user-attachments/assets/3b567203-da44-4a30-969d-6831ef1c6067) · [কী পুনর্বিন্যাস](https://github.com/user-attachments/assets/f5f9809a-259f-46b8-8ee2-dbd527d0baef)

## বিল্ড

Windows 10/11 এবং C++ ডেস্কটপ টুলসহ Visual Studio 2022 বা নতুন সংস্করণ লাগবে। `MIDI++.sln` খুলে `Release x64` বিল্ড করুন। EXE পাবেন `x64/Release`-এ। Visual Studio 2026-এ টুলসেট পরিবর্তনের প্রস্তাব গ্রহণ করুন বা `msbuild MIDI++.sln -p:Configuration=Release -p:Platform=x64 -p:PlatformToolset=v145` চালান।

## পরিকল্পনা

- **অডিও থেকে MIDI আমদানি।** পরিচিত MIDI থেকে তৈরি রেকর্ডিংয়ে [NeuralNote](https://github.com/DamRsn/NeuralNote) পরীক্ষা করে যন্ত্রের অংশ, নোটের সময় ও ড্রামের আঘাত তুলনা করা। আগে এক্সপোর্ট করা MIDI শুনুন। ফল উপযোগী হলে লোকাল ইঞ্জিন হিসেবে [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) মূল্যায়ন করুন। MuScriptor মডেলের ওয়েট CC BY-NC 4.0 লাইসেন্সের অধীন।

## কৃতজ্ঞতা

মতামত ও সহায়তার জন্য **Gene** ও MIDI++ কমিউনিটিকে ধন্যবাদ। লাইভ ইনপুটে [KSMidi](https://github.com/Zephkek/KSMidi) (MIT) ব্যবহার করা হয়।

## লাইসেন্স

GPL-3.0। [LICENSE](../../LICENSE) দেখুন।
