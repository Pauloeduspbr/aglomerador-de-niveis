//+------------------------------------------------------------------+
//|                                        TV_03_KmeansSR.mq5        |
//|   Porte MQL5 do "Support & Resistance AI (K means/median)"       |
//|   Pine v5 original: (c) ThinkLogicAI                             |
//|                                                                  |
//|   LICENCA: Mozilla Public License 2.0                            |
//|   https://mozilla.org/MPL/2.0/                                   |
//|   Permite uso comercial; exige manter o aviso e publicar          |
//|   alteracoes do codigo coberto. (Diferente da maioria do lote,    |
//|   que e CC BY-NC-SA e proibe uso comercial.)                     |
//|                                                                  |
//| Agrupa os ultimos `trainN` fechamentos em k clusters 1D. Cada    |
//| centro vira um nivel de suporte/resistencia, com banda de +-1    |
//| desvio e um painel de densidade. Motor em kmeans_sr.dll (C++);   |
//| contrato completo em cpp/03_kmeans_sr/kmeans_sr.h.               |
//|                                                                  |
//| LAYOUT DOS PLOTS (ver as armadilhas registradas na memoria do    |
//| projeto): nenhum DRAW_COLOR_* e nenhum buffer de indice de cor,  |
//| entao TODOS os buffers permanecem legiveis por CopyBuffer. As    |
//| cores de cada DRAW_FILLING estao declaradas no #property, sem o  |
//| que o MT5 cai nas cores padrao dele.                             |
//| Ordem: preenchimentos (fundo) -> bordas -> linhas de centro.     |
//|                                                                  |
//| Requer "Permitir importacoes de DLL" HABILITADO.                 |
//+------------------------------------------------------------------+
#property copyright "Porte C++/MQL5 — original (c) ThinkLogicAI (MPL-2.0)"
#property link      "https://mozilla.org/MPL/2.0/"
#property version   "1.00"
#property description "K-means/K-median clustering dos fechamentos como suporte e resistencia"
#property description "Motor em kmeans_sr.dll. Original MPL-2.0 (c) ThinkLogicAI."

#property indicator_chart_window
#property indicator_buffers 25
#property indicator_plots   20

//--- 0..4: preenchimento das bandas (cor do cluster, bem escurecida
//    para imitar a transparencia 90 do Pine sobre fundo preto)
#property indicator_label1  "Band 1"
#property indicator_type1   DRAW_FILLING
#property indicator_color1  C'0,30,0',C'0,30,0'
#property indicator_label2  "Band 2"
#property indicator_type2   DRAW_FILLING
#property indicator_color2  C'30,0,0',C'30,0,0'
#property indicator_label3  "Band 3"
#property indicator_type3   DRAW_FILLING
#property indicator_color3  C'0,0,34',C'0,0,34'
#property indicator_label4  "Band 4"
#property indicator_type4   DRAW_FILLING
#property indicator_color4  C'30,20,0',C'30,20,0'
#property indicator_label5  "Band 5"
#property indicator_type5   DRAW_FILLING
#property indicator_color5  C'30,30,0',C'30,30,0'
//--- 5..14: bordas das bandas (brancas finas, como no Pine)
#property indicator_label6  "B1 Up"
#property indicator_type6   DRAW_LINE
#property indicator_color6  C'90,90,90'
#property indicator_style6  STYLE_DOT
#property indicator_label7  "B1 Lo"
#property indicator_type7   DRAW_LINE
#property indicator_color7  C'90,90,90'
#property indicator_style7  STYLE_DOT
#property indicator_label8  "B2 Up"
#property indicator_type8   DRAW_LINE
#property indicator_color8  C'90,90,90'
#property indicator_style8  STYLE_DOT
#property indicator_label9  "B2 Lo"
#property indicator_type9   DRAW_LINE
#property indicator_color9  C'90,90,90'
#property indicator_style9  STYLE_DOT
#property indicator_label10 "B3 Up"
#property indicator_type10  DRAW_LINE
#property indicator_color10 C'90,90,90'
#property indicator_style10 STYLE_DOT
#property indicator_label11 "B3 Lo"
#property indicator_type11  DRAW_LINE
#property indicator_color11 C'90,90,90'
#property indicator_style11 STYLE_DOT
#property indicator_label12 "B4 Up"
#property indicator_type12  DRAW_LINE
#property indicator_color12 C'90,90,90'
#property indicator_style12 STYLE_DOT
#property indicator_label13 "B4 Lo"
#property indicator_type13  DRAW_LINE
#property indicator_color13 C'90,90,90'
#property indicator_style13 STYLE_DOT
#property indicator_label14 "B5 Up"
#property indicator_type14  DRAW_LINE
#property indicator_color14 C'90,90,90'
#property indicator_style14 STYLE_DOT
#property indicator_label15 "B5 Lo"
#property indicator_type15  DRAW_LINE
#property indicator_color15 C'90,90,90'
#property indicator_style15 STYLE_DOT
//--- 15..19: as linhas de centro (o nivel S/R propriamente dito)
#property indicator_label16 "Cluster 1"
#property indicator_type16  DRAW_LINE
#property indicator_color16 clrLime
#property indicator_width16 2
#property indicator_label17 "Cluster 2"
#property indicator_type17  DRAW_LINE
#property indicator_color17 clrRed
#property indicator_width17 2
#property indicator_label18 "Cluster 3"
#property indicator_type18  DRAW_LINE
#property indicator_color18 clrDodgerBlue
#property indicator_width18 2
#property indicator_label19 "Cluster 4"
#property indicator_type19  DRAW_LINE
#property indicator_color19 clrOrange
#property indicator_width19 2
#property indicator_label20 "Cluster 5"
#property indicator_type20  DRAW_LINE
#property indicator_color20 clrYellow
#property indicator_width20 2

#define EXPECTED_ABI_VERSION 1
#define MAXK       5
#define OBJ_PREFIX "TV03_KM_"

#import "kmeans_sr.dll"
int KmVersion(void);
int KmCalculate(const double &close[], int size, int atBar,
                int k, int method, int trainN, int maxIter, int errMode,
                double &centers[], double &sds[], double &counts[], double &info[]);
#import

enum ENUM_KM_METHOD { KM_MEANS = 0, KM_MEDIAN = 1 };
//--- STABLE=0 de proposito: o MT5 reaproveita inputs salvos, entao o
//    valor 0 de configuracoes antigas cai no modo correto sozinho.
enum ENUM_KM_ERR    { ERR_STABLE = 0, ERR_AUTHOR = 1 };

//--- ATENCAO: nada de `input group` (desloca os parametros de iCustom)
input int            InpK        = 3;          // Number of clusters (3..5)
input ENUM_KM_METHOD InpMethod   = KM_MEANS;   // Cluster Method
input int            InpTrainN   = 252;        // Bars back to train on (20..1000)
input bool           InpShowBand = true;       // Show SD bands
input bool           InpShowPanel= true;       // Mostrar painel de densidade
input ENUM_KM_ERR    InpErrMode  = ERR_STABLE; // Criterio de parada (STABLE=k-means correto)
input int            InpMaxIter  = 100;        // Teto de iteracoes

double Fa0[],Fb0[],Fa1[],Fb1[],Fa2[],Fb2[],Fa3[],Fb3[],Fa4[],Fb4[];
double U0[],L0[],U1[],L1[],U2[],L2[],U3[],L3[],U4[],L4[];
double C0[],C1[],C2[],C3[],C4[];

datetime g_lastBar = 0;

//+------------------------------------------------------------------+
int OnInit()
{
   const int v = KmVersion();
   if(v != EXPECTED_ABI_VERSION)
   {
      PrintFormat("[TV_03_KM] ABI incompativel: kmeans_sr.dll=%d, esperado=%d. "
                  "Recompile (cpp/03_kmeans_sr/build.sh).", v, EXPECTED_ABI_VERSION);
      return INIT_FAILED;
   }
   if(InpK < 3 || InpK > MAXK)
   { Print("[TV_03_KM] Number of clusters deve estar em [3,5]."); return INIT_PARAMETERS_INCORRECT; }
   if(InpTrainN < 20 || InpTrainN > 1000)
   { Print("[TV_03_KM] Bars back to train on deve estar em [20,1000]."); return INIT_PARAMETERS_INCORRECT; }
   if(InpMaxIter < 1 || InpMaxIter > 10000)
   { Print("[TV_03_KM] Teto de iteracoes deve estar em [1,10000]."); return INIT_PARAMETERS_INCORRECT; }

   //--- a ordem TEM de seguir a dos plots: FILLING=2 buffers, LINE=1
   SetIndexBuffer(0,  Fa0, INDICATOR_DATA); SetIndexBuffer(1,  Fb0, INDICATOR_DATA);
   SetIndexBuffer(2,  Fa1, INDICATOR_DATA); SetIndexBuffer(3,  Fb1, INDICATOR_DATA);
   SetIndexBuffer(4,  Fa2, INDICATOR_DATA); SetIndexBuffer(5,  Fb2, INDICATOR_DATA);
   SetIndexBuffer(6,  Fa3, INDICATOR_DATA); SetIndexBuffer(7,  Fb3, INDICATOR_DATA);
   SetIndexBuffer(8,  Fa4, INDICATOR_DATA); SetIndexBuffer(9,  Fb4, INDICATOR_DATA);
   SetIndexBuffer(10, U0, INDICATOR_DATA);  SetIndexBuffer(11, L0, INDICATOR_DATA);
   SetIndexBuffer(12, U1, INDICATOR_DATA);  SetIndexBuffer(13, L1, INDICATOR_DATA);
   SetIndexBuffer(14, U2, INDICATOR_DATA);  SetIndexBuffer(15, L2, INDICATOR_DATA);
   SetIndexBuffer(16, U3, INDICATOR_DATA);  SetIndexBuffer(17, L3, INDICATOR_DATA);
   SetIndexBuffer(18, U4, INDICATOR_DATA);  SetIndexBuffer(19, L4, INDICATOR_DATA);
   SetIndexBuffer(20, C0, INDICATOR_DATA);  SetIndexBuffer(21, C1, INDICATOR_DATA);
   SetIndexBuffer(22, C2, INDICATOR_DATA);  SetIndexBuffer(23, C3, INDICATOR_DATA);
   SetIndexBuffer(24, C4, INDICATOR_DATA);

   ArraySetAsSeries(Fa0,false);ArraySetAsSeries(Fb0,false);
   ArraySetAsSeries(Fa1,false);ArraySetAsSeries(Fb1,false);
   ArraySetAsSeries(Fa2,false);ArraySetAsSeries(Fb2,false);
   ArraySetAsSeries(Fa3,false);ArraySetAsSeries(Fb3,false);
   ArraySetAsSeries(Fa4,false);ArraySetAsSeries(Fb4,false);
   ArraySetAsSeries(U0,false);ArraySetAsSeries(L0,false);
   ArraySetAsSeries(U1,false);ArraySetAsSeries(L1,false);
   ArraySetAsSeries(U2,false);ArraySetAsSeries(L2,false);
   ArraySetAsSeries(U3,false);ArraySetAsSeries(L3,false);
   ArraySetAsSeries(U4,false);ArraySetAsSeries(L4,false);
   ArraySetAsSeries(C0,false);ArraySetAsSeries(C1,false);
   ArraySetAsSeries(C2,false);ArraySetAsSeries(C3,false);
   ArraySetAsSeries(C4,false);

   for(int i = 0; i < 20; ++i) PlotIndexSetDouble(i, PLOT_EMPTY_VALUE, EMPTY_VALUE);

   //--- desliga os plots dos clusters que o usuario nao pediu
   for(int j = InpK; j < MAXK; ++j)
   {
      PlotIndexSetInteger(j,        PLOT_DRAW_TYPE, DRAW_NONE);  // fill
      PlotIndexSetInteger(5 + j*2,  PLOT_DRAW_TYPE, DRAW_NONE);  // borda sup
      PlotIndexSetInteger(6 + j*2,  PLOT_DRAW_TYPE, DRAW_NONE);  // borda inf
      PlotIndexSetInteger(15 + j,   PLOT_DRAW_TYPE, DRAW_NONE);  // centro
   }
   if(!InpShowBand)
      for(int j = 0; j < MAXK; ++j)
      {
         PlotIndexSetInteger(j,       PLOT_DRAW_TYPE, DRAW_NONE);
         PlotIndexSetInteger(5 + j*2, PLOT_DRAW_TYPE, DRAW_NONE);
         PlotIndexSetInteger(6 + j*2, PLOT_DRAW_TYPE, DRAW_NONE);
      }

   g_lastBar = 0;
   IndicatorSetString(INDICATOR_SHORTNAME,
                      StringFormat("K clustering (k=%d, %s, %d bars)", InpK,
                                   InpMethod == KM_MEANS ? "means" : "median", InpTrainN));
   return INIT_SUCCEEDED;
}

//+------------------------------------------------------------------+
void OnDeinit(const int reason)
{
   ObjectsDeleteAll(0, OBJ_PREFIX);
   ChartRedraw();
}

//+------------------------------------------------------------------+
void PanelLine(const int row, const string txt, const color col)
{
   const string n = OBJ_PREFIX + "P" + IntegerToString(row);
   if(ObjectFind(0, n) < 0)
   {
      ObjectCreate(0, n, OBJ_LABEL, 0, 0, 0);
      ObjectSetInteger(0, n, OBJPROP_CORNER, CORNER_RIGHT_UPPER);
      ObjectSetInteger(0, n, OBJPROP_XDISTANCE, 12);
      ObjectSetInteger(0, n, OBJPROP_ANCHOR, ANCHOR_RIGHT_UPPER);
      ObjectSetInteger(0, n, OBJPROP_FONTSIZE, 9);
      ObjectSetInteger(0, n, OBJPROP_SELECTABLE, false);
      ObjectSetString(0, n, OBJPROP_FONT, "Consolas");
   }
   ObjectSetInteger(0, n, OBJPROP_YDISTANCE, 16 + row*15);
   ObjectSetInteger(0, n, OBJPROP_COLOR, col);
   ObjectSetString(0, n, OBJPROP_TEXT, txt);
}

//+------------------------------------------------------------------+
int OnCalculate(const int rates_total,
                const int prev_calculated,
                const datetime &time[],
                const double &open[],
                const double &high[],
                const double &low[],
                const double &close[],
                const long &tick_volume[],
                const long &volume[],
                const int &spread[])
{
   if(rates_total < InpTrainN + 5) return 0;

   //--- o Pine recalcula a cada tick (barstate.islast); aqui so em
   //    barra nova, que da o mesmo resultado e nao pesa no terminal
   if(prev_calculated > 0 && g_lastBar == time[rates_total-1]) return rates_total;
   g_lastBar = time[rates_total-1];

   double ce[], sd[], cn[], info[];
   ArrayResize(ce,MAXK); ArrayResize(sd,MAXK);
   ArrayResize(cn,MAXK); ArrayResize(info,4);
   ArraySetAsSeries(ce,false); ArraySetAsSeries(sd,false);
   ArraySetAsSeries(cn,false); ArraySetAsSeries(info,false);

   const int rc = KmCalculate(close, rates_total, rates_total-1,
                              InpK, (int)InpMethod, InpTrainN, InpMaxIter,
                              (int)InpErrMode, ce, sd, cn, info);
   if(rc <= 0)
   {
      PrintFormat("[TV_03_KM] KmCalculate falhou (rc=%d, barras=%d, trainN=%d)",
                  rc, rates_total, InpTrainN);
      return 0;
   }

   //--- os niveis sao horizontais: o mesmo valor em todas as barras
   for(int i = 0; i < rates_total; ++i)
   {
      Fa0[i]=Fb0[i]=Fa1[i]=Fb1[i]=Fa2[i]=Fb2[i]=Fa3[i]=Fb3[i]=Fa4[i]=Fb4[i]=EMPTY_VALUE;
      U0[i]=L0[i]=U1[i]=L1[i]=U2[i]=L2[i]=U3[i]=L3[i]=U4[i]=L4[i]=EMPTY_VALUE;
      C0[i]=C1[i]=C2[i]=C3[i]=C4[i]=EMPTY_VALUE;
   }

   for(int j = 0; j < InpK; ++j)
   {
      if(ce[j] != ce[j] || cn[j] <= 0) continue;   // NaN ou cluster vazio
      const double up = ce[j] + sd[j];
      const double lo = ce[j] - sd[j];
      for(int i = 0; i < rates_total; ++i)
      {
         switch(j)
         {
            case 0: C0[i]=ce[0]; if(InpShowBand){ Fa0[i]=up; Fb0[i]=lo; U0[i]=up; L0[i]=lo; } break;
            case 1: C1[i]=ce[1]; if(InpShowBand){ Fa1[i]=up; Fb1[i]=lo; U1[i]=up; L1[i]=lo; } break;
            case 2: C2[i]=ce[2]; if(InpShowBand){ Fa2[i]=up; Fb2[i]=lo; U2[i]=up; L2[i]=lo; } break;
            case 3: C3[i]=ce[3]; if(InpShowBand){ Fa3[i]=up; Fb3[i]=lo; U3[i]=up; L3[i]=lo; } break;
            case 4: C4[i]=ce[4]; if(InpShowBand){ Fa4[i]=up; Fb4[i]=lo; U4[i]=up; L4[i]=lo; } break;
         }
      }
   }

   //--- Em instrumento de preco baixo o criterio do autor encerra na
   //    1a iteracao e a particao nao se refina (ver "defeito de escala"
   //    em cpp/03_kmeans_sr/kmeans_sr.h). Avisa uma vez.
   static bool avisou = false;
   if(!avisou && InpErrMode == ERR_AUTHOR && info[0] <= 3.5)
   {
      avisou = true;
      PrintFormat("[TV_03_KM] Modo ERR_AUTHOR: o laco encerrou em %.0f iteracao porque o "
                  "limiar de parada do original (0.01) e ABSOLUTO e o preco deste simbolo "
                  "(~%.5f) e baixo demais para atingi-lo — os centros nao se refinam e a "
                  "particao fica desequilibrada. Este modo existe para reproduzir o "
                  "TradingView; para um k-means correto use ERR_STABLE (padrao).",
                  info[0], close[rates_total-1]);
   }

   //--- painel de densidade (Pine 176-190: tabela Cluster/Density)
   if(InpShowPanel)
   {
      double denom = 0.0;
      for(int j = 0; j < InpK; ++j) denom += cn[j];

      const color cores[MAXK] = { clrLime, clrRed, clrDodgerBlue, clrOrange, clrYellow };
      PanelLine(0, "Cluster   Nivel   Densidade", clrSilver);
      for(int j = 0; j < InpK; ++j)
      {
         const double pct = (denom > 0) ? 100.0*cn[j]/denom : 0.0;
         PanelLine(j+1, StringFormat("%d   %s   %5.1f%%", j+1,
                                     DoubleToString(ce[j], _Digits), pct), cores[j]);
      }
      //--- diagnostico honesto: quantas iteracoes e se convergiu
      //--- densidade do maior cluster: quanto menor, melhor a particao
      double maior = 0.0;
      for(int j = 0; j < InpK; ++j)
      {
         const double pct = (denom > 0) ? 100.0*cn[j]/denom : 0.0;
         if(pct > maior) maior = pct;
      }
      PanelLine(InpK+1,
                StringFormat("%s | %.0f iter | maior %.1f%%",
                             InpErrMode == ERR_STABLE ? "stable" : "autor",
                             info[0], maior),
                (maior > 45.0 || (InpErrMode == ERR_AUTHOR && info[0] <= 3.5))
                   ? clrOrangeRed : clrGray);
      ChartRedraw();
   }

   return rates_total;
}
//+------------------------------------------------------------------+
