
# Aglomerador de Níveis

Porte C++/MQL5 de um indicador de suporte e resistência por clusterização (categoria estatística / machine learning não supervisionado), para uso no MetaTrader 5.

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
