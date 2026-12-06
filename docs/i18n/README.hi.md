<div align="center">

![MIDI++ Logo](https://github.com/user-attachments/assets/07ee6238-43bc-4080-8514-84848d499851 "MIDI++ Logo")

# MIDI++

[English](../../README.md) · [简体中文](README.zh-Hans.md) · **हिन्दी** · [Español](README.es.md) · [العربية](README.ar.md) · [Français](README.fr.md) · [বাংলা](README.bn.md) · [Português](README.pt.md) · [Bahasa Indonesia](README.id.md) · [اردو](README.ur.md) · [Русский](README.ru.md)

[![Stars](https://img.shields.io/github/stars/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/stargazers)
[![Issues](https://img.shields.io/github/issues/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/issues)
[![Download](https://img.shields.io/github/v/release/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github&label=Download&color=brightgreen)](https://github.com/Zephkek/MIDIPlusPlus/releases/latest)
[![Users Love Us](https://img.shields.io/badge/SourceForge-Users%20Love%20Us-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)
[![Rising Star](https://img.shields.io/badge/SourceForge-Rising%20Star-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)

**MIDI++** किसी MIDI फ़ाइल या MIDI कीबोर्ड के सुर Roblox के वर्चुअल पियानो और कीबोर्ड इनपुट लेने वाले दूसरे ऐप में बजाता है।

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../fork-window-dark.png">
  <img src="../fork-window-light.png" alt="MIDI++" width="651">
</picture>
</div>

मूल MIDI++ को Zeph (Zephkek) ने बनाया। मैंने उनके काम को आगे बढ़ाने के लिए यह फ़ोर्क बनाया। [मूल MIDI++ प्रोजेक्ट](https://github.com/Zephkek/MIDIPlusPlus)

## सुविधाएँ
- **हर सुर बजता है।** दबी हुई कुंजी को दोबारा दबाने से पहले छोड़ा जाता है। एक ही कुंजी से जुड़े सुर (`t` और `T`) कॉर्ड में भी दोनों बजते हैं, और लंबा सुर अपनी अवधि तक बना रहता है।
- **कम विलंब।** रियल-टाइम प्लेबैक थ्रेड उच्च-रिज़ॉल्यूशन टाइमर का उपयोग करता है। हर कॉर्ड के लिए `SendInput` एक बार चलता है और नए सुर पहले भेजे जाते हैं।
- **कर्नेल-स्तरीय MIDI इनपुट** के लिए KSMidi और वैकल्पिक रूप से WinMM।
- **Black MIDI।** लगभग आधे सेकंड में पचास लाख सुर लोड होते हैं और समय पर बजते हैं।
- **केवल गेम विंडो।** दूसरे ऐप में जाने पर सभी कुंजियाँ छूट जाती हैं और गाना रुकता है। MIDI++ पर क्लिक करने पर प्लेबैक चलता रहता है।
- **आउटपुट।** Keys (Roblox के लिए अमेरिकी कीबोर्ड की स्थितियाँ), Typed (आपका कीबोर्ड लेआउट) और MidiConnect।
- **टेम्पो, सुर बदलना, वेलोसिटी कर्व, वादन शैली, हर ट्रैक के लिए म्यूट और सोलो, और लाइट व डार्क थीम।**
- **स्वचालित ट्रांसपोज़।** गाने की टोनैलिटी पहचानकर गेम का पियानो समायोजित करता है। इससे अधिक सुर साधारण कुंजियों पर बजते हैं और उनकी पिच बनी रहती है। `config.json` में `AUTO_TRANSPOSE.ENABLED` चालू करें।

## जल्दी शुरू करें
1. नवीनतम रिलीज़ डाउनलोड करें, उसे निकालें और `MIDI++.exe` चलाएँ।
2. `.mid` फ़ाइलें `midi` फ़ोल्डर में रखें और एक गाना चुनें।
3. गेम की विंडो में क्लिक करके **F1** दबाएँ, या **Play** चुनें।

**F1** बजाता या रोकता है, **F2** 10 सेकंड पीछे, **F3** 10 सेकंड आगे और **F4** प्लेबैक रोककर सभी कुंजियाँ छोड़ता है। अगर गेम व्यवस्थापक के तौर पर चल रहा है, तो MIDI++ भी उसी तरह चलाएँ।

## वादन शैलियाँ

**Style…** में **Original**, **Beginner**, **Intermediate**, **Maestro**, **Superman** या **Manual** चुनें, फिर **Apply** दबाएँ। पूर्वावलोकन और गेम दोनों में वही संसाधित MIDI बजता है। सभी शैलियों में **Stagger chords** पहले से चालू है। मूल समय रखने के लिए इसे Original में बंद करें। Superman पिच, वेलोसिटी और टेम्पो बनाए रखता है। Beginner हल्का ठहराव जोड़ता है और चाहें तो कॉर्ड के अंदरूनी सुर या तेज़ दोहराव छोड़ सकता है। Manual में समय, छोड़े जाने वाले सुर और विराम बदल सकते हैं। गाना फिर लोड होता है और अपनी जगह बनाए रखता है। लाइव MIDI इनपुट पहले की तरह चलता है।

## कॉन्फ़िगरेशन

`config.json` फ़ाइल `MIDI++.exe` के पास होती है। `KEY_MAPPINGS` अमेरिकी कीबोर्ड के वर्ण, विराम चिह्न, `ctrl+q` जैसे संयोजन और `VK_SPACE` जैसे कुंजी नाम लेता है। `MIDI_SETTINGS.LIVE_WAIT_MODE` में `BLOCK` (डिफ़ॉल्ट), `SPIN_THEN_BLOCK` या `SPIN` चुन सकते हैं। कोई मान पढ़ा न जाए तो डिफ़ॉल्ट मान उपयोग होता है और उसकी जानकारी लॉग में आती है।

## मॉडल से मिले सुर बजाएँ

मॉडल का आउटपुट `name.notes.json` के रूप में `midi` फ़ोल्डर में रखें और **Refresh** दबाएँ। ट्रैक चुनकर सुनने के लिए **Preview audio** दबाएँ। गेम में भेजने के लिए **Load**, फिर **Play** दबाएँ। MIDI++ सुरों के इवेंट सीधे पढ़ता है और दोनों आउटपुट में चुनी हुई शैली लागू करता है।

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

समय पूरे मिलीसेकंड में रखें। MIDI सुर 0 से 127 और वेलोसिटी 1 से 127 तक हो सकती है। 88-कुंजी पियानो के लिए 21 से 108 तक के सुर इस्तेमाल करें। कॉर्ड के सुरों को एक ही शुरुआती समय दें। एक कुंजी के समान पिच वाले सुरों को एक-दूसरे पर चढ़ने से बचाएँ। वैकल्पिक `bpm` का डिफ़ॉल्ट 120 है और यह शैली के लिए टेम्पो तय करने में मदद करता है।

आठ बार की मौलिक रचना [Midnight Lantern](../examples/Midnight%20Lantern.notes.json) आज़माएँ।

## डेमो

[कम विलंब](https://github.com/user-attachments/assets/3b567203-da44-4a30-969d-6831ef1c6067) · [कुंजियाँ बदलना](https://github.com/user-attachments/assets/f5f9809a-259f-46b8-8ee2-dbd527d0baef)

## बिल्ड करना

Windows 10/11 और C++ डेस्कटॉप टूल वाला Visual Studio 2022 या नया संस्करण चाहिए। `MIDI++.sln` खोलकर `Release x64` बिल्ड करें। EXE `x64/Release` में मिलेगा। Visual Studio 2026 में टूलसेट बदलने का सुझाव स्वीकार करें या `msbuild MIDI++.sln -p:Configuration=Release -p:Platform=x64 -p:PlatformToolset=v145` चलाएँ।

## आगे की योजना

- **ऑडियो से MIDI आयात।** किसी ज्ञात MIDI से बनाई गई रिकॉर्डिंग पर [NeuralNote](https://github.com/DamRsn/NeuralNote) आज़माना और वाद्यों के भागों, सुरों के समय और ड्रम की चोटों की तुलना करना। पहले निर्यात किया गया MIDI सुनें। परिणाम ठीक हों तो [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) को स्थानीय इंजन के तौर पर परखें। MuScriptor के मॉडल वेट CC BY-NC 4.0 के अंतर्गत हैं।

## आभार

सुझाव और सहयोग के लिए **Gene** तथा MIDI++ समुदाय को धन्यवाद। लाइव इनपुट [KSMidi](https://github.com/Zephkek/KSMidi) (MIT) का उपयोग करता है।

## लाइसेंस

GPL-3.0। [LICENSE](../../LICENSE) देखें।
