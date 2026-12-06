<div align="center">

![MIDI++ Logo](https://github.com/user-attachments/assets/07ee6238-43bc-4080-8514-84848d499851 "MIDI++ Logo")

# MIDI++

[English](../../README.md) · [简体中文](README.zh-Hans.md) · [हिन्दी](README.hi.md) · [Español](README.es.md) · [العربية](README.ar.md) · [Français](README.fr.md) · [বাংলা](README.bn.md) · [Português](README.pt.md) · [Bahasa Indonesia](README.id.md) · **اردو** · [Русский](README.ru.md)

[![Stars](https://img.shields.io/github/stars/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/stargazers)
[![Issues](https://img.shields.io/github/issues/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/issues)
[![Download](https://img.shields.io/github/v/release/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github&label=Download&color=brightgreen)](https://github.com/Zephkek/MIDIPlusPlus/releases/latest)
[![Users Love Us](https://img.shields.io/badge/SourceForge-Users%20Love%20Us-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)
[![Rising Star](https://img.shields.io/badge/SourceForge-Rising%20Star-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)

**MIDI++**، MIDI فائل یا MIDI کی بورڈ کے نوٹ Roblox کے ورچوئل پیانو اور کی بورڈ ان پٹ قبول کرنے والی دوسری ایپس میں بجاتا ہے۔

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../fork-window-dark.png">
  <img src="../fork-window-light.png" alt="MIDI++" width="651">
</picture>
</div>

اصل MIDI++ کو Zeph (Zephkek) نے بنایا۔ میں نے ان کے کام کو آگے بڑھانے کے لیے یہ فورک بنایا۔ [اصل MIDI++ پروجیکٹ](https://github.com/Zephkek/MIDIPlusPlus)

## خصوصیات
- **ہر نوٹ بجتا ہے۔** کسی دبی ہوئی کلید کو دوبارہ دبانے سے پہلے چھوڑا جاتا ہے۔ ایک کلید استعمال کرنے والے دونوں نوٹ (`t` اور `T`) ایک ہی کورڈ میں بھی بجتے ہیں اور لمبا نوٹ اپنی مدت تک دبا رہتا ہے۔
- **کم تاخیر۔** ریئل ٹائم پلے بیک تھریڈ تیز ریزولوشن والا ٹائمر استعمال کرتا ہے۔ ہر کورڈ کے لیے `SendInput` ایک بار چلتا ہے اور نئے نوٹ پہلے بھیجے جاتے ہیں۔
- **کرنل کی سطح پر MIDI اِن پٹ** کے لیے KSMidi استعمال ہوتا ہے اور WinMM متبادل ہے۔
- **Black MIDI۔** تقریباً آدھے سیکنڈ میں پچاس لاکھ نوٹ لوڈ ہوتے ہیں اور وقت پر بجتے ہیں۔
- **صرف گیم کی ونڈو۔** دوسری ایپ میں جانے پر تمام کلیدیں چھوٹ جاتی ہیں اور پلے بیک رک جاتا ہے۔ MIDI++ پر کلک کرنے سے پلے بیک جاری رہتا ہے۔
- **آؤٹ پٹ۔** Keys (Roblox کے لیے امریکی کی بورڈ کی کلیدوں کی جگہیں)، Typed (آپ کا کی بورڈ لے آؤٹ) اور MidiConnect۔
- **رفتار، گانے کی کلید، ویلاسٹی کے منحنی خطوط، بجانے کے انداز، ہر ٹریک کو خاموش کرنے یا اکیلا بجانے کے اختیارات، اور ہلکی و گہری تھیم۔**
- **خودکار ٹرانسپوزیشن۔** گانے کی کلید پہچان کر گیم کے پیانو کو ترتیب دیتا ہے، تاکہ سروں کی پچ برقرار رکھتے ہوئے زیادہ نوٹ عام کلیدوں پر بجیں۔ `config.json` میں `AUTO_TRANSPOSE.ENABLED` فعال کریں۔

## فوری آغاز
1. تازہ ترین ریلیز ڈاؤن لوڈ کریں، اسے ان زپ کریں اور `MIDI++.exe` چلائیں۔
2. `.mid` فائلیں `midi` فولڈر میں رکھیں اور کوئی دھن منتخب کریں۔
3. گیم کی ونڈو میں کلک کر کے **F1** دبائیں، یا **Play** پر کلک کریں۔

**F1** بجانا شروع یا عارضی طور پر روکتا ہے، **F2** دس سیکنڈ پیچھے، **F3** دس سیکنڈ آگے، اور **F4** پلے بیک روک کر تمام کلیدیں چھوڑ دیتا ہے۔ اگر گیم منتظم کی اجازت سے چل رہی ہو تو MIDI++ بھی انہی اجازتوں کے ساتھ چلائیں۔

## بجانے کے انداز

**Style…** میں **Original**، **Beginner**، **Intermediate**، **Maestro**، **Superman** یا **Manual** منتخب کریں، پھر **Apply** دبائیں۔ پیشگی سماعت اور گیم دونوں میں ایک ہی پروسیس شدہ MIDI بجتا ہے۔ تمام اندازوں میں **Stagger chords** پہلے سے فعال ہے۔ اصل وقت برقرار رکھنے کے لیے اسے Original میں بند کریں۔ Superman نوٹوں کی پچ، ویلاسٹی اور رفتار برقرار رکھتا ہے۔ Beginner ہلکی جھجک شامل کرتا ہے اور اختیاری طور پر کورڈ کے درمیانی نوٹ یا تیز تکرار چھوڑ سکتا ہے۔ Manual میں وقت، چھوڑے جانے والے نوٹ اور وقفے کنٹرول کیے جا سکتے ہیں۔ دوبارہ لوڈ ہونے پر دھن اپنی جگہ سے جاری ہو سکتی ہے۔ لائیو MIDI ان پٹ پہلے کی طرح کام کرتا ہے۔

## ترتیبات

`config.json`، `MIDI++.exe` کے ساتھ ہوتا ہے۔ `KEY_MAPPINGS` امریکی کی بورڈ کے حروف، اوقاف، `ctrl+q` جیسے مجموعے اور `VK_SPACE` جیسے نام قبول کرتا ہے۔ `MIDI_SETTINGS.LIVE_WAIT_MODE` میں `BLOCK` (طے شدہ)، `SPIN_THEN_BLOCK` یا `SPIN` استعمال کریں۔ اگر قدر پڑھی نہ جا سکے تو طے شدہ قدر استعمال ہوتی ہے اور یہ بات لاگ میں درج ہوتی ہے۔

## ماڈل کے نوٹ بجانا

ماڈل کا آؤٹ پٹ `name.notes.json` کے نام سے `midi` فولڈر میں محفوظ کریں اور **Refresh** دبائیں۔ ٹریک منتخب کر کے سننے کے لیے **Preview audio** دبائیں۔ گیم میں بھیجنے کے لیے **Load** اور پھر **Play** دبائیں۔ MIDI++ نوٹ ایونٹس براہ راست پڑھتا ہے اور دونوں آؤٹ پٹس میں منتخب انداز استعمال کرتا ہے۔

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

وقت پورے ملی سیکنڈ میں دیں۔ MIDI نوٹ کے نمبر 0 سے 127 اور ویلاسٹی 1 سے 127 تک ہے۔ 88 کلیدوں کے پیانو کے لیے 21 سے 108 تک کے نوٹ استعمال کریں۔ کورڈ کے نوٹ ایک ہی وقت سے شروع کریں۔ ایک ہی کلید پر یکساں پچ والے نوٹوں کو اوورلیپ کرنے سے بچیں۔ اختیاری `bpm` کی طے شدہ قدر 120 ہے اور یہ انداز کی رفتار کے لیے حوالہ دیتی ہے۔

آٹھ میزان کی اصل دھن [Midnight Lantern](../examples/Midnight%20Lantern.notes.json) آزمائیں۔

## نمونے

[کم تاخیر](https://github.com/user-attachments/assets/3b567203-da44-4a30-969d-6831ef1c6067) · [کلیدوں کی نئی نقشہ بندی](https://github.com/user-attachments/assets/f5f9809a-259f-46b8-8ee2-dbd527d0baef)

## بلڈ بنانا

Windows 10/11 اور C++ ڈیسک ٹاپ ٹولز کے ساتھ Visual Studio 2022 یا نیا ورژن درکار ہے۔ `MIDI++.sln` کھول کر `Release x64` بلڈ کریں۔ قابل اجرا فائل `x64/Release` میں ملے گی۔ Visual Studio 2026 میں ٹول سیٹ تبدیل کرنے کی پیشکش قبول کریں یا `msbuild MIDI++.sln -p:Configuration=Release -p:Platform=x64 -p:PlatformToolset=v145` چلائیں۔

## آئندہ کا منصوبہ

- **آڈیو سے MIDI درآمد کرنا۔** ایک معلوم MIDI سے بنائی گئی ریکارڈنگ پر [NeuralNote](https://github.com/DamRsn/NeuralNote) آزمائیں اور سازوں کے حصوں، نوٹوں کے اوقات اور ڈرم کی ضربوں کا موازنہ کریں۔ ابتدا میں برآمد شدہ MIDI سنیں۔ نتائج مناسب ہوں تو مقامی انجن کے طور پر [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) جانچیں۔ MuScriptor ماڈل کے ویٹس CC BY-NC 4.0 کے تحت ہیں۔

## اظہار تشکر

رائے اور تعاون کے لیے **Gene** اور MIDI++ کمیونٹی کا شکریہ۔ لائیو ان پٹ [KSMidi](https://github.com/Zephkek/KSMidi) (MIT) استعمال کرتا ہے۔

## لائسنس

GPL-3.0۔ [LICENSE](../../LICENSE) دیکھیں۔
