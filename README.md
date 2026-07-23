# Aglomerador de Níveis

Porte C++/MQL5 de um indicador de suporte e resistência por clusterização (categoria estatística / machine learning não supervisionado), para uso no MetaTrader 5.

**🇧🇷 Português** · [🇺🇸 English](#english)

![Aglomerador de Níveis](screenshot.png)

## O que é

O indicador aplica clusterização 1D sobre o preço de fechamento dos últimos `train_n` candles (padrão 252): cada fechamento é atribuído ao centro mais próximo e os centros são recalculados iterativamente até convergir (ou até um teto de iterações), agrupando a série em `k` clusters (3 a 5, configurável). O centro de cada cluster vira uma linha horizontal de suporte/resistência.

Dois métodos de centro são suportados:

- **K-means** — o centro é a média dos pontos do cluster (padrão).
- **K-median** — o centro é a mediana, mais robusta a outliers.

Opcionalmente o indicador desenha uma banda de 1 desvio-padrão ao redor de cada centroide (`plot_band`) e um painel no canto superior direito com a densidade (contagem de pontos) de cada cluster — quanto maior a densidade, mais forte o nível relativo a suporte/resistência.

O critério de parada da iteração é configurável: o modo padrão do porte encerra quando nenhum ponto muda de cluster (critério clássico de k-means, independente da escala de preço do ativo); um segundo modo reproduz o critério original do script Pine (limiar absoluto de erro), mantido para quem quer paridade estrita com o comportamento do TradingView.

Este repositório é um porte de um indicador Pine Script da TradingView, de autoria original de **ThinkLogicAI**, reimplementado do zero em C++ (motor de clusterização, compilado como DLL) e MQL5 (buffers, plotagem e painel de densidade, consumindo a DLL via `#import`).

## Instalação — versão pré-compilada

1. Copie `kmeans_sr.dll` para a pasta `MQL5/Libraries` do terminal MetaTrader 5.
2. Copie `TV_03_KmeansSR.ex5` para a pasta `MQL5/Indicators`.
3. Em `Ferramentas → Opções → Expert Advisors`, confirme que "Permitir importação de DLL" está habilitado (o indicador depende da DLL para o cálculo).
4. Reinicie o MetaTrader 5 (ou clique com o botão direito em "Indicadores" no Navegador e escolha "Atualizar").
5. Arraste o indicador do Navegador para o gráfico desejado.

## Build a partir do código-fonte

1. Instale um toolchain g++/MinGW-w64 capaz de gerar DLL x64 (necessário para casar com o MetaTrader 5 de 64 bits).
2. Rode o `build.sh` incluso em `src/cpp/` — ele compila `kmeans_sr.cpp` e gera `kmeans_sr.dll`.
3. Abra `src/mql5/TV_03_KmeansSR.mq5` no MetaEditor do MetaTrader e compile com F7 para gerar `TV_03_KmeansSR.ex5`.
4. Copie os dois artefatos gerados (`kmeans_sr.dll` e `TV_03_KmeansSR.ex5`) para as pastas indicadas na seção de instalação.

## Licença

Este repositório está licenciado sob a Mozilla Public License 2.0 (MPL-2.0); a lógica original em Pine Script é de autoria de ThinkLogicAI.

## Aviso

Uso educacional e de análise técnica. Este indicador não constitui recomendação de investimento.

---

## English

C++/MQL5 port of a clustering-based support & resistance indicator (statistical / unsupervised machine-learning category) for MetaTrader 5.

![Aglomerador de Níveis](screenshot.png)

### What it is

The indicator applies 1D clustering to the closing price of the last `train_n` candles (default 252): each close is assigned to its nearest center, and the centers are recomputed iteratively until convergence (or an iteration cap), grouping the series into `k` clusters (3 to 5, configurable). Each cluster center becomes a horizontal support/resistance line.

Two centering methods are supported:

- **K-means** — the center is the mean of the cluster's points (default).
- **K-median** — the center is the median, more robust to outliers.

Optionally the indicator draws a 1-standard-deviation band around each centroid (`plot_band`) and a panel in the top-right corner showing the density (point count) of each cluster — the higher the density, the stronger the level as support/resistance.

The iteration stopping criterion is configurable: the port's default mode stops when no point changes cluster (the classic k-means criterion, independent of the asset's price scale); a second mode reproduces the original Pine script's criterion (an absolute error threshold), kept for anyone who wants strict parity with TradingView's behavior.

This repository is a port of a Pine Script indicator from TradingView, originally authored by **ThinkLogicAI**, reimplemented from scratch in C++ (clustering engine, compiled as a DLL) and MQL5 (buffers, plotting, and the density panel, consuming the DLL via `#import`).

### Installation — precompiled version

1. Copy `kmeans_sr.dll` into the MetaTrader 5 terminal's `MQL5/Libraries` folder.
2. Copy `TV_03_KmeansSR.ex5` into `MQL5/Indicators`.
3. Under `Tools → Options → Expert Advisors`, confirm that "Allow DLL imports" is enabled (the indicator depends on the DLL for its calculation).
4. Restart MetaTrader 5 (or right-click "Indicators" in the Navigator and choose "Refresh").
5. Drag the indicator from the Navigator onto the chart.

### Build from source

1. Install a g++/MinGW-w64 toolchain capable of producing an x64 DLL (required to match 64-bit MetaTrader 5).
2. Run the `build.sh` script included in `src/cpp/` — it compiles `kmeans_sr.cpp` and produces `kmeans_sr.dll`.
3. Open `src/mql5/TV_03_KmeansSR.mq5` in MetaEditor and compile with F7 to produce `TV_03_KmeansSR.ex5`.
4. Copy both generated artifacts (`kmeans_sr.dll` and `TV_03_KmeansSR.ex5`) into the folders described in the installation section.

### License

This repository is licensed under the Mozilla Public License 2.0 (MPL-2.0); the original Pine Script logic was authored by ThinkLogicAI.

### Disclaimer

Educational and technical-analysis use only. This indicator does not constitute investment advice.
