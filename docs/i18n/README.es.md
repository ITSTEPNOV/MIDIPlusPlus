<div align="center">

![MIDI++ Logo](https://github.com/user-attachments/assets/07ee6238-43bc-4080-8514-84848d499851 "MIDI++ Logo")

# MIDI++

[English](../../README.md) · [简体中文](README.zh-Hans.md) · [हिन्दी](README.hi.md) · **Español** · [العربية](README.ar.md) · [Français](README.fr.md) · [বাংলা](README.bn.md) · [Português](README.pt.md) · [Bahasa Indonesia](README.id.md) · [اردو](README.ur.md) · [Русский](README.ru.md)

[![Stars](https://img.shields.io/github/stars/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/stargazers)
[![Issues](https://img.shields.io/github/issues/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/issues)
[![Download](https://img.shields.io/github/v/release/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github&label=Download&color=brightgreen)](https://github.com/Zephkek/MIDIPlusPlus/releases/latest)
[![Users Love Us](https://img.shields.io/badge/SourceForge-Users%20Love%20Us-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)
[![Rising Star](https://img.shields.io/badge/SourceForge-Rising%20Star-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)

**MIDI++** reproduce archivos MIDI y envía las notas de un teclado MIDI a los pianos de Roblox y a otras aplicaciones que aceptan entrada de teclado.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../fork-window-dark.png">
  <img src="../fork-window-light.png" alt="MIDI++" width="651">
</picture>
</div>

Zeph (Zephkek) desarrolló el MIDI++ original. Creé esta bifurcación para continuar su trabajo. [Proyecto MIDI++ original](https://github.com/Zephkek/MIDIPlusPlus)

## Funciones
- **Suenan todas las notas.** Cada tecla se suelta antes de volver a pulsarse. Si dos notas comparten tecla (`t` y `T`), suenan ambas incluso en un acorde, y se mantiene la más larga.
- **Baja latencia.** Un hilo en tiempo real usa un temporizador de alta resolución y una llamada a `SendInput` por acorde. Las notas nuevas van primero.
- **Entrada MIDI en el núcleo** mediante KSMidi, con WinMM como alternativa.
- **Black MIDI.** Carga cinco millones de notas en aproximadamente medio segundo y las reproduce a tiempo.
- **Solo la ventana del juego.** Al cambiar a otra aplicación se sueltan las teclas y la canción se pausa. Al hacer clic en MIDI++ la reproducción continúa.
- **Salidas.** Keys (posiciones del teclado estadounidense para Roblox), Typed (tu distribución) y MidiConnect.
- **Tempo, tonalidad, curvas de intensidad, estilos, silencio y solo por pista, y temas claro y oscuro.**
- **Transposición automática.** Detecta la tonalidad y ajusta el piano del juego para usar más teclas sin modificadores y conservar la altura de las notas. Actívala con `AUTO_TRANSPOSE.ENABLED` en `config.json`.

## Inicio rápido
1. Descarga la última versión, descomprímela y ejecuta `MIDI++.exe`.
2. Pon los archivos `.mid` en la carpeta `midi` y elige una canción.
3. Haz clic en la ventana del juego y pulsa **F1**, o pulsa **Play**.

**F1** reproduce o pausa, **F2** retrocede 10 s, **F3** avanza 10 s y **F4** detiene y suelta todas las teclas. Si ejecutas el juego como administrador, ejecuta MIDI++ con los mismos permisos.

## Estilos de interpretación

En **Style…**, elige **Original**, **Beginner**, **Intermediate**, **Maestro**, **Superman** o **Manual**, luego pulsa **Apply**. La escucha previa y el juego usan el mismo MIDI procesado. **Stagger chords** viene activado en todos los estilos. Desactívalo en Original para conservar los tiempos exactos. Superman conserva alturas, intensidades y tempo. Beginner añade vacilaciones y permite omitir notas internas de acordes o repeticiones rápidas. Manual ofrece controles de tiempo, omisiones y pausas. La canción se recarga conservando su posición. La entrada MIDI en directo sigue igual.

## Configuración

`config.json` está junto a `MIDI++.exe`. `KEY_MAPPINGS` admite caracteres del teclado estadounidense, signos de puntuación, combinaciones como `ctrl+q` y nombres como `VK_SPACE`. Para `MIDI_SETTINGS.LIVE_WAIT_MODE` están `BLOCK` (por defecto), `SPIN_THEN_BLOCK` y `SPIN`. Si un valor no se puede leer, se usa el predeterminado y se avisa en el registro.

## Reproducir notas de un modelo

Guarda la salida del modelo como `name.notes.json` en la carpeta `midi` y pulsa **Refresh**. Elige la pista y pulsa **Preview audio** para escucharla, o **Load** y luego **Play** para enviarla al juego. MIDI++ lee los eventos de nota directamente y aplica el estilo elegido a ambas salidas.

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

Usa tiempos enteros en milisegundos, notas MIDI del 0 al 127 e intensidades del 1 al 127. Para 88 teclas, usa las notas 21 a 108. Las notas de un acorde tienen el mismo inicio. Evita superponer notas de la misma altura en una tecla. El campo opcional `bpm` tiene un valor predeterminado de 120 y sirve como referencia de tempo.

Prueba [Midnight Lantern](../examples/Midnight%20Lantern.notes.json), una pieza original de ocho compases.

## Demostraciones

[Baja latencia](https://github.com/user-attachments/assets/3b567203-da44-4a30-969d-6831ef1c6067) · [Teclas reasignables](https://github.com/user-attachments/assets/f5f9809a-259f-46b8-8ee2-dbd527d0baef)

## Compilación

Necesitas Windows 10/11 y Visual Studio 2022 o posterior con las herramientas de escritorio de C++. Abre `MIDI++.sln` y compila `Release x64`. El ejecutable queda en `x64/Release`. En Visual Studio 2026, acepta el cambio del conjunto de herramientas o ejecuta `msbuild MIDI++.sln -p:Configuration=Release -p:Platform=x64 -p:PlatformToolset=v145`.

## Planes

- **Importación de audio a MIDI.** Evaluar [NeuralNote](https://github.com/DamRsn/NeuralNote) con audio de un MIDI conocido y comparar las partes instrumentales, los tiempos y los golpes de batería. Empezar escuchando el MIDI exportado. Si funciona bien, evaluar [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) como motor local. Los pesos de MuScriptor se distribuyen bajo CC BY-NC 4.0.

## Agradecimientos

Gracias a **Gene** y a la comunidad de MIDI++ por los comentarios y el apoyo. La entrada en directo usa [KSMidi](https://github.com/Zephkek/KSMidi) (MIT).

## Licencia

GPL-3.0. Consulta [LICENSE](../../LICENSE).
