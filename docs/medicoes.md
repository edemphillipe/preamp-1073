# Medições do Ruby 73 x especificações publicadas do 1073

**Importante:** isto é uma comparação com os **dados publicados** do 1073 (manual/especificações do fabricante
e o comportamento conhecido do circuito: frequências das chaves, inclinação do filtro, distorção e nível máximo).
Não é uma comparação com uma unidade física, que nós também não temos. Unidades reais variam entre si
(idade, transformadores, reformas), então "igual ao 1073" sempre quer dizer "dentro do que se espera de um 1073".

Calibração usada: **0 dBFS = +18 dBu** (padrão comum de estúdio). Assim, o nível de teste da especificação
(+20 dBu) é +2 dBFS e a saída máxima do 1073 (+26 dBu) é +8 dBFS.

Para refazer: `c++ -std=c++17 -O2 -I Source tools/measure.cpp -o measure && python3 tools/analyze.py ./measure docs/medicoes`

## Resultado

| Item | 1073 (publicado) | Ruby 73 (medido) | Situação |
|---|---|---|---|
| Ganho | Mic +20 a +80, Line -10 a +20, degraus de 5 dB | 20 posições de 5 dB, erro 0,00 dB | ✅ igual |
| Resposta com EQ em 0 | ±0,5 dB de 20 Hz a 20 kHz | -0,18 a +0,12 dB | ✅ dentro |
| HPF | 50/80/160/300 Hz, 18 dB/oitava | -3 dB em 50/81/160/300 Hz, 18,0 dB/oitava | ✅ igual |
| LOW | 35/60/110/220 Hz, ±16 dB | ±16 dB, com o "calombo" e a pequena queda acima (~1 dB) | ✅ formato típico |
| MID | 0,36/0,7/1,6/3,2/4,8/7,2 kHz, ±18 dB | pico de 18,0 dB exatamente em cada frequência | ✅ igual |
| HIGH | shelf 12 kHz, ±16 dB | +8 dB em 12 kHz e +12,7 dB em 20 kHz (12 kHz é o ponto médio do shelf) | ⚠️ aproximado |
| Distorção a +20 dBu, 1 kHz | < 0,07% | 0,065% | ✅ dentro |
| Saída máxima | +26 dBu | satura a partir de ~+24 dBu, 3,4% em +26 dBu | ✅ coerente |
| Graves (transformador) | distorção maior nos graves | 0,47% a 40 Hz contra 0,065% a 1 kHz (+20 dBu) | ✅ comportamento esperado |
| Harmônicos | 2ª + 3ª (Classe A + transformador) | 2ª predominante em nível normal, 2ª e 3ª juntas quando força | ✅ coerente |

## O que mudou depois da medição

A primeira versão estava **colorida demais**: tinha ~2% de distorção a +20 dBu, quase 30 vezes mais que o 1073
(< 0,07%), e 6% a 50 Hz. O 1073 real é limpo no nível normal: o "som" dele vem dos transformadores nos graves,
do EQ e de quando você **força o ganho**. Ajustei para bater com a especificação:
- amplificador Classe A praticamente linear até perto de +26 dBu, saturando com joelho suave e assimétrico;
- transformadores com menos saturação (0,5% a 40 Hz em +20 dBu, em vez de 6%);
- resposta de 20 Hz a 20 kHz dentro de ±0,5 dB (antes estava com 0,8 dB de desvio).

**Na prática:** para ter a "sujeira" do 1073, faça como no hardware: suba o GAIN (MIC 60–80) e abaixe o OUTPUT.
Em nível normal ele adiciona peso e cor sutis, não distorção.

## Onde pode diferir de um 1073 real
- **HIGH 12 kHz:** a forma exata do shelf varia nas fontes; usamos um shelf com ponto médio em 12 kHz.
- **Largura (Q) do MID e formato exato do LOW:** baseados no comportamento descrito do circuito indutivo, não em
  medição de uma unidade.
- **Interação com a guitarra/microfone:** no hardware, a impedância de entrada muda o timbre conforme a fonte.
  O botão IMP simula só uma diferença tonal leve.
- **Ruído:** o plugin não adiciona chiado.

## Gráficos
![Resposta plana](medicoes/1-resposta-plana.png)
![HPF](medicoes/2-hpf.png)
![LOW](medicoes/3-low.png)
![MID](medicoes/4-mid.png)
![HIGH](medicoes/5-high.png)
![Distorção x nível](medicoes/6-thd.png)
![Harmônicos](medicoes/7-harmonicos.png)
![Ganho](medicoes/8-ganho.png)
