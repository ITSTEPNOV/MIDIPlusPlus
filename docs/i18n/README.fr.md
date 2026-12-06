<div align="center">

![MIDI++ Logo](https://github.com/user-attachments/assets/07ee6238-43bc-4080-8514-84848d499851 "MIDI++ Logo")

# MIDI++

[English](../../README.md) · [简体中文](README.zh-Hans.md) · [हिन्दी](README.hi.md) · [Español](README.es.md) · [العربية](README.ar.md) · **Français** · [বাংলা](README.bn.md) · [Português](README.pt.md) · [Bahasa Indonesia](README.id.md) · [اردو](README.ur.md) · [Русский](README.ru.md)

[![Stars](https://img.shields.io/github/stars/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/stargazers)
[![Issues](https://img.shields.io/github/issues/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/issues)
[![Download](https://img.shields.io/github/v/release/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github&label=Download&color=brightgreen)](https://github.com/Zephkek/MIDIPlusPlus/releases/latest)
[![Users Love Us](https://img.shields.io/badge/SourceForge-Users%20Love%20Us-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)
[![Rising Star](https://img.shields.io/badge/SourceForge-Rising%20Star-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)

**MIDI++** joue des fichiers MIDI et transmet le jeu d’un clavier MIDI aux pianos de Roblox et aux autres applications qui acceptent la saisie au clavier.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../fork-window-dark.png">
  <img src="../fork-window-light.png" alt="MIDI++" width="651">
</picture>
</div>

Zeph (Zephkek) a développé MIDI++ à l’origine. J’ai créé ce fork pour poursuivre son travail. [Projet MIDI++ original](https://github.com/Zephkek/MIDIPlusPlus)

## Fonctionnalités
- **Chaque note est jouée.** Une touche enfoncée est relâchée avant d’être rejouée. Deux notes associées à la même touche (`t` et `T`) sont toutes deux jouées, même dans un accord. La plus longue reste tenue.
- **Faible latence.** Un thread temps réel utilise un minuteur haute résolution et un appel à `SendInput` par accord. Les nouvelles notes passent en premier.
- **Entrée MIDI au niveau du noyau** via KSMidi, avec WinMM en secours.
- **Black MIDI.** Cinq millions de notes se chargent en une demi-seconde environ et sont jouées à temps.
- **Fenêtre de jeu uniquement.** Passer à une autre application relâche les touches et met le morceau en pause. Cliquer sur MIDI++ laisse la lecture se poursuivre.
- **Sorties.** Keys (positions du clavier américain pour Roblox), Typed (votre disposition) et MidiConnect.
- **Tempo, tonalité, courbes de vélocité, styles, sourdine et solo par piste, thèmes clair et sombre.**
- **Transposition automatique.** Détecte la tonalité et ajuste le piano du jeu pour utiliser davantage de touches sans modificateur tout en conservant la hauteur des notes. Activez `AUTO_TRANSPOSE.ENABLED` dans `config.json`.

## Démarrage rapide
1. Téléchargez la dernière version, décompressez-la et lancez `MIDI++.exe`.
2. Placez les fichiers `.mid` dans le dossier `midi` et choisissez un morceau.
3. Cliquez dans le jeu et appuyez sur **F1**, ou cliquez sur **Play**.

**F1** lance ou suspend la lecture, **F2** recule de 10 s, **F3** avance de 10 s, **F4** arrête et relâche toutes les touches. Si le jeu s’exécute en tant qu’administrateur, lancez MIDI++ avec les mêmes droits.

## Styles d’interprétation

Dans **Style…**, choisissez **Original**, **Beginner**, **Intermediate**, **Maestro**, **Superman** ou **Manual**, puis **Apply**. La préécoute et le jeu utilisent le même MIDI traité. **Stagger chords** est activé par défaut dans tous les styles. Désactivez-le dans Original pour conserver le rythme exact. Superman préserve les hauteurs, les vélocités et le tempo. Beginner ajoute de brèves hésitations et peut omettre des notes internes d’accords ou des répétitions rapides. Manual permet de régler le placement, les omissions et les pauses. Le morceau se recharge en gardant sa position. L’entrée MIDI en direct fonctionne comme auparavant.

## Configuration

`config.json` se trouve à côté de `MIDI++.exe`. `KEY_MAPPINGS` accepte les caractères du clavier américain, la ponctuation, les combinaisons comme `ctrl+q` et les noms comme `VK_SPACE`. `MIDI_SETTINGS.LIVE_WAIT_MODE` accepte `BLOCK` (par défaut), `SPIN_THEN_BLOCK` ou `SPIN`. En cas de valeur illisible, la valeur par défaut est utilisée et le journal l’indique.

## Jouer les notes d’un modèle

Enregistrez la sortie du modèle sous `name.notes.json` dans le dossier `midi` et cliquez sur **Refresh**. Choisissez la piste puis **Preview audio** pour l’écouter, ou **Load** puis **Play** pour l’envoyer au jeu. MIDI++ lit directement les événements et applique le style sélectionné aux deux sorties.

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

Utilisez des temps entiers en millisecondes, des notes MIDI de 0 à 127 et des vélocités de 1 à 127. Pour un piano de 88 touches, utilisez les notes 21 à 108. Les notes d’un accord commencent au même instant. Évitez de superposer des notes de même hauteur associées à une seule touche. Le champ facultatif `bpm` vaut 120 par défaut et donne un repère de tempo.

Essayez [Midnight Lantern](../examples/Midnight%20Lantern.notes.json), un morceau original de huit mesures.

## Démonstrations

[Faible latence](https://github.com/user-attachments/assets/3b567203-da44-4a30-969d-6831ef1c6067) · [Touches réassignables](https://github.com/user-attachments/assets/f5f9809a-259f-46b8-8ee2-dbd527d0baef)

## Compilation

Il faut Windows 10/11 et Visual Studio 2022 ou plus récent, avec les outils C++ pour applications de bureau. Ouvrez `MIDI++.sln` et compilez `Release x64`. L’exécutable se trouve dans `x64/Release`. Dans Visual Studio 2026, acceptez la mise à niveau des outils ou exécutez `msbuild MIDI++.sln -p:Configuration=Release -p:Platform=x64 -p:PlatformToolset=v145`.

## Feuille de route

- **Import audio vers MIDI.** Évaluer [NeuralNote](https://github.com/DamRsn/NeuralNote) sur un enregistrement produit à partir d’un MIDI connu. Comparer les parties instrumentales, le placement des notes et les frappes de batterie. Commencer par écouter le MIDI exporté. Si le résultat convient, évaluer [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) comme moteur local. Les poids du modèle MuScriptor sont sous CC BY-NC 4.0.

## Remerciements

Merci à **Gene** et à la communauté MIDI++ pour leurs retours et leur soutien. L’entrée en direct utilise [KSMidi](https://github.com/Zephkek/KSMidi) (MIT).

## Licence

GPL-3.0. Voir [LICENSE](../../LICENSE).
