# Ruby 73: pré-amp Classe A + EQ (estilo 1073)

Plugin Audio Unit para **Logic Pro** (macOS), inspirado no clássico módulo britânico de pré-amp e EQ "1073".
Funciona em **Mac Apple Silicon (M1/M2/M3/M4) e Mac Intel** (Universal Binary), em canais **mono e estéreo**.
Também sai em VST3, caso use outra DAW.

<img src="docs/screenshot.png" width="360" alt="Painel do Ruby 73">

> "Neve" e "1073" são referências ao equipamento que inspirou este projeto. O plugin não usa nome, logo
> ou arte da marca: o nome dele é **Ruby 73**.

## Controles (os mesmos do hardware)

| Controle | O que faz |
|---|---|
| **GAIN** (knob vermelho) | Chave de ganho com posições **LINE -10 a +20** e **MIC 20 a 80**, de 5 em 5 dB. Quanto mais alto em MIC, mais estágios Classe A trabalham e mais "cor" (harmônicos). **MIC 50 = ganho unitário.** |
| **OUTPUT** | Trim de saída (-30 a +10 dB) para compensar o volume depois de subir o ganho. |
| **HIGH 12 kHz** | Shelf de agudos fixo em 12 kHz, ±16 dB. |
| **MID** (concêntrico) | Anel externo: frequência 360 Hz, 700 Hz, 1.6, 3.2, 4.8, 7.2 kHz. Knob interno: ±18 dB. |
| **LOW** (concêntrico) | Anel externo: OFF, 35, 60, 110, 220 Hz. Knob interno: ±16 dB, com o "calombo" característico do shelf indutivo. |
| **HIGH PASS** | Filtro passa-altas de 18 dB/oitava: OFF, 50, 80, 160, 300 Hz. |
| **EQ IN** | Liga/desliga o equalizador (luz vermelha = ligado). |
| **PHASE** | Inverte a polaridade. |
| **IMP LO/HI** | Impedância de entrada: apagado = 300 Ω (mais encorpado), aceso = 1200 Ω (mais aberto). |
| **LEVEL** | Medidor de saída (L/R). |

Tamanho da janela: botão **TAM** na barra de cima (Pequeno, Médio, Grande, Muito grande) ou arraste o canto inferior direito. O tamanho fica salvo.

Dicas: duplo clique num knob de EQ ou no OUTPUT volta para 0 dB. Arraste para cima/baixo para girar.

### Como o som é modelado
- Transformador de entrada e de saída com saturação que aumenta nos graves (como o núcleo do transformador real).
- Estágios Classe A assimétricos: 2ª harmônica predominante em níveis normais e 3ª quando você força.
- EQ com as frequências e curvas do original (shelf de graves com overshoot, mid largo, HPF de 18 dB/oit).
- Processamento interno em 4x oversampling para não gerar aliasing na saturação.
- Em estéreo os dois lados usam as mesmas regulagens (linkados), cada um com seu próprio processamento.

Calibrado pelas especificações publicadas do 1073 (0 dBFS = +18 dBu): distorção de 0,065% a +20 dBu
(especificação: < 0,07%), saturação perto de +26 dBu, resposta dentro de ±0,5 dB de 20 Hz a 20 kHz.
Para "sujar" como no hardware, suba o GAIN e abaixe o OUTPUT. Veja [docs/medicoes.md](docs/medicoes.md).

## Presets

Na barra do topo do plugin:
- **< / >** passam pelos presets; a lista mostra os de **FÁBRICA** (guitarra DI, amp microfonado, crunch,
  solo, violão, baixo, voz, bus estéreo, saturação) e os **MEUS PRESETS**.
- **SALVAR** guarda a regulagem atual com o nome que você escolher.
- **APAGAR** remove um preset seu.

Os presets ficam em `~/Library/Audio/Presets/Edem Audio/Ruby 73/` (dá para copiar entre o MacBook e o iMac).
O menu de presets do próprio Logic também funciona, e a regulagem é salva junto com o projeto.

## Como baixar e instalar no Logic

1. Abra a aba **Actions** deste repositório no GitHub e clique na execução mais recente com o ✅ verde.
2. Lá embaixo, em **Artifacts**, baixe **Ruby73-Instalador-macOS** e dê dois cliques no zip para abrir.
3. Dê dois cliques em **Ruby73-Installer.pkg** e siga as telas (Continuar > Instalar, com a senha do Mac).
4. Feche e abra o Logic. O plugin aparece em **Audio Units > Edem Audio > Ruby 73**.
5. Faça o mesmo no outro Mac.

**Se o macOS disser que não pode abrir porque o desenvolvedor não foi verificado** (o instalador não tem
assinatura paga da Apple):
- Clique em **OK** (ou "Concluído") no aviso.
- Abra **Ajustes do Sistema > Privacidade e Segurança**, role até o fim e clique em **Abrir Mesmo Assim**
  ao lado de "Ruby73-Installer.pkg". Confirme com a senha e o instalador abre.
- Em macOS mais antigos (Ventura ou anterior) basta clicar com o botão direito no .pkg > **Abrir** > **Abrir**.

O instalador coloca o Audio Unit em `/Library/Audio/Plug-Ins/Components` e o VST3 em
`/Library/Audio/Plug-Ins/VST3`. Em "Personalizar" dá para instalar só o Audio Unit.

Se o Logic disser que o plugin falhou na validação: Logic Pro > Configurações > Plug-in Manager,
selecione o Ruby 73 e clique em **Reset & Rescan Selection**.

## Para desenvolvedores

Requer CMake 3.22+ e Xcode. O JUCE 8 é baixado automaticamente.

```bash
cmake -B build -G Xcode
cmake --build build --config Release --target Ruby73_AU Ruby73_VST3
```

Testes do DSP (rodam em qualquer sistema):

```bash
c++ -std=c++17 -O2 -I Source tests/dsp_tests.cpp -o dsp_tests && ./dsp_tests
```

O workflow `.github/workflows/build-macos.yml` compila o Universal Binary, assina (ad-hoc), valida com
`auval`, gera o instalador `.pkg` (testado instalando no próprio runner) e publica. Ao criar uma tag `v1.0.0`, o instalador também vai para a página de Releases.

Estrutura:
- `Source/dsp/Ruby73DSP.h`: todo o processamento de áudio (C++ puro).
- `Source/PluginProcessor.*`: parâmetros, oversampling, mono/estéreo.
- `Source/PluginEditor.*`, `Source/LookAndFeel73.*`: painel e knobs (desenhados em vetor, redimensionável).
- `Source/PresetManager.*`: presets de fábrica e do usuário.
