<div align="center">

![MIDI++ Logo](https://github.com/user-attachments/assets/07ee6238-43bc-4080-8514-84848d499851 "MIDI++ Logo")

# MIDI++

[English](../../README.md) · [简体中文](README.zh-Hans.md) · [हिन्दी](README.hi.md) · [Español](README.es.md) · [العربية](README.ar.md) · [Français](README.fr.md) · [বাংলা](README.bn.md) · **Português** · [Bahasa Indonesia](README.id.md) · [اردو](README.ur.md) · [Русский](README.ru.md)

[![Stars](https://img.shields.io/github/stars/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/stargazers)
[![Issues](https://img.shields.io/github/issues/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github)](https://github.com/Zephkek/MIDIPlusPlus/issues)
[![Download](https://img.shields.io/github/v/release/Zephkek/MIDIPlusPlus?style=for-the-badge&logo=github&label=Download&color=brightgreen)](https://github.com/Zephkek/MIDIPlusPlus/releases/latest)
[![Users Love Us](https://img.shields.io/badge/SourceForge-Users%20Love%20Us-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)
[![Rising Star](https://img.shields.io/badge/SourceForge-Rising%20Star-orange?style=for-the-badge&logo=sourceforge)](https://sourceforge.net/projects/midiplusplus/)

**MIDI++** reproduz arquivos MIDI e envia as notas de um teclado MIDI para os pianos do Roblox e outros aplicativos que aceitam entrada de teclado.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="../fork-window-dark.png">
  <img src="../fork-window-light.png" alt="MIDI++" width="651">
</picture>
</div>

Zeph (Zephkek) desenvolveu o MIDI++ original. Criei este fork para continuar o trabalho dele. [Projeto MIDI++ original](https://github.com/Zephkek/MIDIPlusPlus)

## Recursos
- **Todas as notas são tocadas.** A tecla é solta antes de ser pressionada novamente. Se duas notas usam a mesma tecla (`t` e `T`), ambas soam, mesmo em um acorde. A de maior duração permanece pressionada.
- **Baixa latência.** A reprodução usa uma thread em tempo real com temporizador de alta resolução e uma chamada a `SendInput` por acorde. As novas notas são enviadas primeiro.
- **Entrada MIDI no kernel** via KSMidi, com WinMM como alternativa.
- **Black MIDI.** Carrega cinco milhões de notas em cerca de meio segundo e as reproduz no tempo certo.
- **Somente janela do jogo.** Ao mudar para outro aplicativo, as teclas são soltas e a faixa é pausada. Clicar no MIDI++ mantém a reprodução.
- **Saídas.** Keys (posições do teclado americano para Roblox), Typed (seu layout de teclado) e MidiConnect.
- **Andamento, tonalidade, curvas de velocidade, estilos, silenciamento e solo por faixa, temas claro e escuro.**
- **Transposição automática.** Detecta a tonalidade e ajusta o piano do jogo para usar mais teclas sem modificadores, preservando a altura das notas. Ative `AUTO_TRANSPOSE.ENABLED` em `config.json`.

## Início rápido
1. Baixe a versão mais recente, extraia o arquivo e execute `MIDI++.exe`.
2. Coloque os arquivos `.mid` na pasta `midi` e selecione uma faixa.
3. Clique na janela do jogo e pressione **F1**, ou clique em **Play**.

**F1** reproduz ou pausa, **F2** volta 10 s, **F3** avança 10 s, **F4** para e solta todas as teclas. Se o jogo estiver como administrador, execute o MIDI++ com as mesmas permissões.

## Estilos de interpretação

Clique em **Style…**, escolha **Original**, **Beginner**, **Intermediate**, **Maestro**, **Superman** ou **Manual** e selecione **Apply**. A prévia e o jogo usam o mesmo MIDI processado. **Stagger chords** vem ativado em todos os estilos. Desative no Original para manter a temporização exata. Superman preserva alturas, velocidades e andamento. Beginner introduz pequenas hesitações e pode omitir notas internas dos acordes ou repetições rápidas. Manual permite ajustar tempos, omissões e pausas. A faixa é recarregada mantendo a posição. A entrada MIDI ao vivo segue igual.

## Configuração

`config.json` fica ao lado de `MIDI++.exe`. `KEY_MAPPINGS` aceita caracteres do teclado americano, pontuação, combinações como `ctrl+q` e nomes como `VK_SPACE`. `MIDI_SETTINGS.LIVE_WAIT_MODE` aceita `BLOCK` (padrão), `SPIN_THEN_BLOCK` ou `SPIN`. Se o valor não puder ser lido, o padrão é usado e o registro é atualizado.

## Reproduzir notas de um modelo

Salve a saída do modelo como `name.notes.json` na pasta `midi` e clique em **Refresh**. Selecione a faixa e clique em **Preview audio** para ouvir, ou em **Load** e depois **Play** para enviar as notas ao jogo. O MIDI++ lê os eventos diretamente e usa o estilo escolhido nas duas saídas.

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

Use tempos inteiros em milissegundos, notas MIDI de 0 a 127 e velocidades de 1 a 127. Para 88 teclas, use as notas 21 a 108. Para formar um acorde, dê às notas o mesmo tempo de início. Evite sobrepor notas da mesma altura na mesma tecla. O campo opcional `bpm` tem valor padrão 120 e fornece uma referência de andamento.

Experimente [Midnight Lantern](../examples/Midnight%20Lantern.notes.json), uma peça original de oito compassos.

## Demonstrações

[Baixa latência](https://github.com/user-attachments/assets/3b567203-da44-4a30-969d-6831ef1c6067) · [Teclas remapeáveis](https://github.com/user-attachments/assets/f5f9809a-259f-46b8-8ee2-dbd527d0baef)

## Compilação

Use Windows 10/11 e Visual Studio 2022 ou posterior com as ferramentas de desenvolvimento de desktop em C++. Abra `MIDI++.sln` e compile `Release x64`. O executável fica em `x64/Release`. No Visual Studio 2026, aceite a atualização do conjunto de ferramentas ou execute `msbuild MIDI++.sln -p:Configuration=Release -p:Platform=x64 -p:PlatformToolset=v145`.

## Planos

- **Importação de áudio para MIDI.** Avaliar o [NeuralNote](https://github.com/DamRsn/NeuralNote) com uma gravação gerada a partir de um MIDI conhecido e comparar partes, tempos de notas e batidas da bateria. Começar ouvindo o MIDI exportado. Se o resultado for adequado, avaliar [muscriptor.cpp](https://github.com/DamRsn/muscriptor.cpp) como motor local. Os pesos do MuScriptor são licenciados sob CC BY-NC 4.0.

## Agradecimentos

Agradecimentos a **Gene** e à comunidade MIDI++ pelas sugestões e pelo apoio. A entrada ao vivo usa [KSMidi](https://github.com/Zephkek/KSMidi) (MIT).

## Licença

GPL-3.0. Consulte [LICENSE](../../LICENSE).
