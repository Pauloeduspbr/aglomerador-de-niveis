//+------------------------------------------------------------------+
//| kmeans_sr.h                                                      |
//| Engine C++ do "Support & Resistance AI (K means/median)"         |
//| (c) ThinkLogicAI — MPL-2.0, Pine v5                              |
//|                                                                  |
//| Porte de:                                                        |
//|   indicadores_tradingview/03_Support_Resistance_AI_K_means_...   |
//|   source.pine  (299 linhas)                                      |
//|                                                                  |
//| LICENCA: Mozilla Public License 2.0 — permite uso comercial,     |
//| exige manter o aviso de licenca e publicar alteracoes do codigo  |
//| coberto. Diferente da maioria do lote (CC BY-NC-SA).             |
//|                                                                  |
//| O QUE O MOTOR FAZ                                                 |
//| Agrupa os ultimos `trainN` fechamentos em `k` clusters 1D por     |
//| k-means (centro = media) ou k-median (centro = mediana). Os       |
//| centros viram niveis de suporte/resistencia; o desvio de cada     |
//| cluster vira uma banda; a contagem vira a "densidade" do nivel.   |
//|                                                                  |
//| TRES PARTICULARIDADES DO ORIGINAL, PRESERVADAS                    |
//| 1) ERRO DE CONVERGENCIA SOMA AS DIFERENCAS ANTES DE ELEVAR AO     |
//|    QUADRADO (linha 168: `math.pow(subtract_array(clust,mu),2)`,   |
//|    com subtract_array = soma de (a[i]-b[i])). Nao e a soma dos    |
//|    quadrados: diferencas de sinais opostos SE CANCELAM, e o laco  |
//|    pode parar antes dos centros estabilizarem de fato. Replicado. |
//| 2) BUG DE CAPITALIZACAO NO DESVIO (linha 70): compara com         |
//|    "k means" minusculo, enquanto o input e "K means" maiusculo.   |
//|    A condicao NUNCA e verdadeira, entao `array.stdev` (linha 71)  |
//|    e codigo morto e o desvio sempre vem do calculo manual das     |
//|    linhas 73-76. Na pratica e inocuo — com ddof=0 o calculo       |
//|    manual em torno da media da o mesmo desvio populacional que    |
//|    array.stdev — mas o ramo continua morto. Replicado.            |
//| 3) INICIALIZACAO DOS CENTROS (linha 129):                         |
//|      clust[0] = x[floor(trainN*0.02)]                             |
//|      clust[i] = x[floor(trainN*(i/k))]  para i > 0                |
//|    ATENCAO ao `i/k`: em Pine a divisao entre dois int so trunca   |
//|    quando AMBOS sao `const int`. Aqui `i` e variavel de laco e    |
//|    `k` vem de input, entao o resultado e FLOAT e os centros ficam |
//|    espalhados pela serie. Se fosse divisao inteira, todos os      |
//|    centros (menos o primeiro) colapsariam em x[0]. Usamos float.  |
//|                                                                   |
//| DEFEITO DE ESCALA DO ORIGINAL (medido, nao suposto)               |
//| O laco do autor e `while err > .01` com limiar ABSOLUTO, e o err   |
//| esta na unidade do PRECO ao quadrado. Em instrumentos de preco     |
//| baixo isso torna o criterio inatingivel de tao frouxo: medido em   |
//| EURUSD H1 (preco ~1.10), o laco encerra na PRIMEIRA iteracao e os  |
//| centros ficam sendo apenas a media dos grupos formados pelos       |
//| centros INICIAIS, sem nenhum refinamento — a particao resultante   |
//| NAO e otima (reatribuir os pontos aos centros devolvidos da        |
//| 105/88/59 em vez dos 128/54/70 reportados). Em acoes ou indices    |
//| (preco 100+) o mesmo limiar permite varias iteracoes, e por isso   |
//| o defeito passa despercebido nos exemplos do autor.               |
//| KM_ERR_STABLE corrige usando o criterio classico do k-means —      |
//| parar quando nenhum ponto muda de cluster — que independe da       |
//| escala do instrumento, e por isso e o PADRAO do wrapper MQL5.      |
//| Medido em EURUSD H1 (densidade do maior cluster, menor = melhor):  |
//|   k=3  autor 50.8% (1 iter)  ->  stable 40.9% (5 iter)             |
//|   k=4  autor 34.1% (1 iter)  ->  stable 29.4% (5 iter)             |
//|   k=5  autor 26.6% (1 iter)  ->  stable 26.6% (14 iter)            |
//| O print do autor no S&P 500 mostra 20/25/30/25 com k=4 — equilibrio|
//| que so o criterio estavel reproduz em instrumento de preco baixo.  |
//|                                                                   |
//| DECISAO DECLARADA: mediana de amostra PAR                         |
//| A documentacao do Pine nao especifica o que `array.median`        |
//| devolve quando o array tem tamanho par. Adotamos a convencao      |
//| estatistica (media dos dois centrais). Se o TradingView usar o    |
//| elemento inferior, os centros do modo K median divergem um pouco; |
//| o modo K means (padrao) nao e afetado.                            |
//|                                                                   |
//| SEM ESTADO: a DLL nao guarda nada entre chamadas (ver a licao do  |
//| porte #04 registrada na memoria do projeto).                      |
//| Fronteira: apenas int/double/ponteiros.                           |
//+------------------------------------------------------------------+
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#define KM_ABI_VERSION 1
#define KM_MAX_K       5      /* o Pine limita o input a [3,5]      */
#define KM_INFO_SLOTS  4

/* criterio de parada do laco.
   KM_ERR_STRICT (soma dos quadrados) EXISTIU e foi REMOVIDO: medido em
   EURUSD H1 com k=3,4,5 deu resultado IDENTICO ao do autor nos tres
   casos, porque o gargalo nao e o cancelamento de sinais e sim o limiar
   0.01 ABSOLUTO. Manter um modo que nunca muda nada so aumentaria a
   superficie de erro.

   ATENCAO A NUMERACAO: STABLE e ZERO de proposito. O MT5 preserva os
   valores de input ja salvos no grafico, entao trocar so o "default" do
   wrapper NAO muda nada para quem ja tinha o indicador anexado - foi
   exatamente o que aconteceu ao promover o modo estavel a padrao. Com
   STABLE=0, qualquer configuracao antiga passa a apontar para o modo
   correto sem o usuario precisar reanexar. */
#define KM_ERR_STABLE 0  /* para quando as ATRIBUICOES param de mudar     */
#define KM_ERR_AUTHOR 1  /* (soma das diferencas)^2, limiar 0.01 absoluto */

/* metodo do centro */
#define KM_METHOD_MEANS  0    /* centro = media    (padrao do Pine) */
#define KM_METHOD_MEDIAN 1    /* centro = mediana                   */

__declspec(dllexport) int __stdcall KmVersion(void);

//+------------------------------------------------------------------+
//| KmCalculate — agrupa os fechamentos e devolve os niveis           |
//|                                                                   |
//| ENTRADA                                                           |
//|   close[]  serie de fechamento (indice 0 = barra mais ANTIGA)     |
//|   size     tamanho da serie                                       |
//|   atBar    barra de referencia (o Pine usa barstate.islast).      |
//|            A amostra sao os fechamentos de atBar-1 ate            |
//|            atBar-trainN, como no laco `for i = 1 to train_n`.     |
//|                                                                   |
//| PARAMETROS                                                        |
//|   k        numero de clusters, 3..5 (Pine: minval 3, maxval 5)    |
//|   method   KM_METHOD_MEANS ou KM_METHOD_MEDIAN                    |
//|   trainN   barras de treino, 20..1000                             |
//|   maxIter  teto de iteracoes. O Pine usa `while err > .01` SEM    |
//|            limite; aqui o teto existe para nao travar o terminal  |
//|            se o criterio da particularidade 1 nao convergir.      |
//|   errMode  criterio de parada. AUTHOR e o padrao, para bater com  |
//|            o TradingView. Ver o DEFEITO DE ESCALA logo abaixo.    |
//|                                                                   |
//| SAIDA (arrays de k elementos)                                     |
//|   centers  centro de cada cluster (o nivel S/R). NaN se vazio.    |
//|   sds      desvio de cada cluster (meia-largura da banda)         |
//|   counts   quantos fechamentos caíram em cada cluster             |
//|   info[0]  iteracoes executadas                                   |
//|   info[1]  1 se convergiu (err <= 0.01), 0 se estourou maxIter    |
//|   info[2]  erro final                                             |
//|   info[3]  1 se algum cluster ficou vazio                         |
//|   Qualquer ponteiro de saida pode ser NULL.                       |
//|                                                                   |
//| Os clusters saem ORDENADOS por centro crescente, para que o       |
//| nivel 1 seja sempre o mais baixo (o Pine nao ordena, e a cor de   |
//| cada nivel muda de posicao a cada recalculo).                     |
//|                                                                   |
//| Retorno: k em caso de sucesso; -1 em argumento invalido.          |
//+------------------------------------------------------------------+
__declspec(dllexport) int __stdcall KmCalculate(
   const double *close, int size, int atBar,
   int k, int method, int trainN, int maxIter, int errMode,
   double *centers, double *sds, double *counts, double *info);

#ifdef __cplusplus
}
#endif
