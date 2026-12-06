<div align="center">

![MIDI++ Logo](https://github.com/user-attachments/assets/07ee6238-43bc-4080-8514-84848d499851 "MIDI++ Logo")

# MIDI++

[English](../../README.md) · [简体中文](README.zh-Hans.md) · [हिन्दी](README.hi.md) · [Español](README.es.md) · **العربية** · [Français](README.fr.md) · [বাংলা](README.bn.md) · [Português](README.pt.md) · [Bahasa Indonesia](README.id.md) · [اردو](README.ur.md) · [Русский](README.ru.md)

[![Stars](https://img.shields.io/github/stars/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/stargazers)
[![Issues](https://img.shields.io/github/issues/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/issues)
[![Download](https://img.shields.io/github/v/release/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github&label=Download&color=brightgreen)](https://github.com/Zephkek/MIDIPlusPlus/releases/latest)
[![Users Love Us](https://img.shields.io/badge/SourceForge-Users%20Love%20Us-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)
[![Rising Star](https://img.shields.io/badge/SourceForge-Rising%20Star-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)

يشغّل **MIDI++** ملفات MIDI ويرسل عزف لوحة مفاتيح MIDI إلى آلات البيانو الافتراضية في Roblox وإلى التطبيقات الأخرى التي تستقبل إدخال لوحة المفاتيح.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../fork-window-dark.png">
  <img src="../fork-window-light.png" alt="MIDI++" width="651">
</picture>
</div>

طوّر Zeph ‏(Zephkek) برنامج MIDI++ الأصلي. أنشأتُ هذه النسخة المتفرعة لمواصلة عمله. [مشروع MIDI++ الأصلي](https://github.com/Zephkek/MIDIPlusPlus)

## المزايا
- **تُعزف كل نغمة.** يحرّر البرنامج المفتاح المضغوط قبل ضغطه مجددًا. وإذا اشتركت نغمتان في مفتاح واحد، مثل `t` و`T`، تُعزفان حتى في التآلف نفسه، وتبقى الأطول مضغوطة.
- **زمن استجابة منخفض.** يعمل مسار التشغيل في الوقت الفعلي بمؤقّت عالي الدقة واستدعاء واحد لـ `SendInput` لكل تآلف. تُرسل النغمات الجديدة أولًا.
- **إدخال MIDI على مستوى النواة** عبر KSMidi، مع WinMM كخيار احتياطي.
- **Black MIDI.** يمكن تحميل خمسة ملايين نغمة في نحو نصف ثانية وعزفها في أوقاتها.
- **نافذة اللعبة فقط.** يؤدي الانتقال إلى تطبيق آخر إلى تحرير المفاتيح وإيقاف التشغيل مؤقتًا. النقر على MIDI++ يترك التشغيل مستمرًا.
- **أوضاع الإخراج.** Keys (مواضع المفاتيح الأمريكية في Roblox)، وTyped (تخطيط لوحة مفاتيحك)، وMidiConnect.
- **السرعة والمقام ومنحنيات قوة العزف وأنماط الأداء وكتم المسارات وعزلها، مع مظهر فاتح وآخر داكن.**
- **النقل التلقائي.** يكتشف مقام المقطوعة ويضبط بيانو اللعبة لاستخدام مزيد من المفاتيح العادية مع الحفاظ على طبقة النغمات. فعّل `AUTO_TRANSPOSE.ENABLED` في `config.json`.

## البدء السريع
1. نزّل الإصدار الأحدث، وفك ضغطه، ثم شغّل `MIDI++.exe`.
2. ضع ملفات `.mid` في مجلد `midi` واختر مقطوعة.
3. انقر داخل نافذة اللعبة واضغط **F1**، أو انقر **Play**.

**F1** للتشغيل والإيقاف المؤقت، و**F2** للرجوع 10 ثوانٍ، و**F3** للتقدّم 10 ثوانٍ، و**F4** للإيقاف وتحرير جميع المفاتيح. إذا كانت اللعبة تعمل بصلاحيات المسؤول، فشغّل MIDI++ بالصلاحيات نفسها.

## أنماط الأداء

انقر **Style…** واختر **Original** أو **Beginner** أو **Intermediate** أو **Maestro** أو **Superman** أو **Manual**، ثم انقر **Apply**. تستخدم المعاينة واللعبة MIDI المعالج نفسه. خيار **Stagger chords** مفعّل افتراضيًا في كل الأنماط. أوقفه في Original للحفاظ على التوقيت الأصلي بالدقة نفسها. يحافظ Superman على طبقات النغمات وقوتها وسرعة المقطوعة. يضيف Beginner تردّدًا قصيرًا ويمكنه تجاوز نغمات داخلية في التآلفات أو تكرارات سريعة. يتيح Manual ضبط التوقيت والتجاوز والتوقفات. تُعاد المقطوعة إلى موضعها عند تحميلها مجددًا. يستمر إدخال MIDI المباشر على حاله.

## الإعدادات

يوجد `config.json` بجانب `MIDI++.exe`. يقبل `KEY_MAPPINGS` رموز لوحة المفاتيح الأمريكية وعلامات الترقيم، وتركيبات مثل `ctrl+q` وأسماء مثل `VK_SPACE`. يقبل `MIDI_SETTINGS.LIVE_WAIT_MODE` القيم `BLOCK` (الافتراضية) و`SPIN_THEN_BLOCK` و`SPIN`. إذا تعذّرت قراءة قيمة، تُستخدم القيمة الافتراضية ويُسجّل ذلك في السجل.

## عزف نغمات من نموذج

احفظ مخرجات النموذج باسم `name.notes.json` داخل مجلد `midi`، ثم انقر **Refresh**. اختر المقطوعة وانقر **Preview audio** للاستماع، أو **Load** ثم **Play** لإرسال النغمات إلى اللعبة. يقرأ MIDI++ أحداث النغمات مباشرة ويطبّق نمط الأداء المختار على كلا المخرجين.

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

استخدم أزمنة صحيحة بالميلي ثانية وأرقام MIDI من 0 إلى 127 وقوة عزف من 1 إلى 127. للبيانو ذي 88 مفتاحًا، استخدم الأرقام من 21 إلى 108. تتشارك نغمات التآلف وقت البدء. تجنّب تداخل نغمات بالطبقة نفسها إذا كانت تستخدم مفتاحًا واحدًا. قيمة الحقل الاختياري `bpm` هي 120 افتراضيًا، وهو مرجع لسرعة الأداء.

جرّب [Midnight Lantern](../examples/Midnight%20Lantern.notes.json)، وهي مقطوعة أصلية من ثمانية موازير.

## عروض توضيحية

[زمن استجابة منخفض](https://github.com/user-attachments/assets/3b567203-da44-4a30-969d-6831ef1c6067) · [إعادة تعيين المفاتيح](https://github.com/user-attachments/assets/f5f9809a-259f-46b8-8ee2-dbd527d0baef)

## البناء

يلزم Windows 10/11 وVisual Studio 2022 أو أحدث، مع أدوات تطوير تطبيقات سطح المكتب بلغة C++. افتح `MIDI++.sln` وابنِ `Release x64`. يظهر الملف التنفيذي في `x64/Release`. في Visual Studio 2026، وافق على تحديث مجموعة الأدوات أو نفّذ `msbuild MIDI++.sln -p:Configuration=Release -p:Platform=x64 -p:PlatformToolset=v145`.

## خطة التطوير

- **استيراد الصوت إلى MIDI.** اختبار [NeuralNote](https://github.com/DamRsn/NeuralNote) على تسجيل مصنوع من ملف MIDI معروف ومقارنة أجزاء الآلات وتوقيت النغمات وضربات الطبول. ابدأ بالاستماع إلى ملف MIDI المصدّر. إذا كانت النتائج مناسبة، فاختبر [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) كمحرّك محلي. أوزان نموذج MuScriptor مرخّصة بموجب CC BY-NC 4.0.

## شكر وتقدير

شكرًا لـ **Gene** ولمجتمع MIDI++ على الملاحظات والدعم. يستخدم الإدخال المباشر [KSMidi](https://github.com/Zephkek/KSMidi) بترخيص MIT.

## الترخيص

GPL-3.0. راجع [LICENSE](../../LICENSE).
