//+------------------------------------------------------------------+
//| test_kmeans.cpp — teste de mesa da kmeans_sr.dll                |
//|                                                                  |
//| Os testes que carregam o peso da prova:                          |
//|   T3 com grupos SEPARADOS e conhecidos, os centros encontrados   |
//|      tem de bater com os centros reais (senao nao e clustering)  |
//|   T6 apos convergir, cada ponto pertence ao centro MAIS PROXIMO  |
//|      (propriedade definidora do k-means)                         |
//|   T7 k-median difere de k-means em amostra assimetrica           |
//+------------------------------------------------------------------+
#include <windows.h>
#include <cstdio>
#include <cmath>
#include <vector>
#include <algorithm>

#define KM_MEANS  0
#define KM_MEDIAN 1
#define ERR_AUTHOR 1
#define ERR_STABLE 0

typedef int (__stdcall *fn_ver_t)(void);
typedef int (__stdcall *fn_calc_t)(const double*, int, int, int, int, int, int, int,
                                   double*, double*, double*, double*);

static fn_ver_t  KmVersion = nullptr;
static fn_calc_t KmCalc    = nullptr;
static int g_fail = 0;

static void check(bool ok, const char *name, const char *detail = "")
{
   std::printf("%-6s %s %s\n", ok ? "[ OK ]" : "[FAIL]", name, detail);
   if(!ok) ++g_fail;
}

//--- serie onde os fechamentos se concentram em torno de 3 patamares
static void make_3groups(std::vector<double> &c, int n)
{
   c.resize(n);
   for(int i = 0; i < n; ++i)
   {
      //--- blocos de 7 barras por patamar. Alternar a cada barra (i%3)
      //    faria os indices de inicializacao (6,60,120,180,240 — todos
      //    multiplos de 3) cairem SEMPRE no mesmo grupo, e o k-means
      //    ficaria preso num minimo local por artefato do teste.
      const int grupo = (i / 7) % 3;
      const double base = (grupo == 0) ? 100.0 : (grupo == 1) ? 130.0 : 160.0;
      c[i] = base + 1.5*std::sin(i*7.13);   // ruido deterministico, +-1.5
   }
}

int main()
{
   HMODULE hm = LoadLibraryA("kmeans_sr.dll");
   if(!hm){ std::printf("[FAIL] LoadLibrary erro %lu\n", GetLastError()); return 1; }
   KmVersion = (fn_ver_t)(void*)GetProcAddress(hm,"KmVersion");
   KmCalc    = (fn_calc_t)(void*)GetProcAddress(hm,"KmCalculate");
   if(!KmVersion||!KmCalc){ std::printf("[FAIL] GetProcAddress\n"); return 1; }

   check(KmVersion()==1, "T1 ABI version == 1");

   const int N = 400, TRAIN = 300;
   std::vector<double> c;
   make_3groups(c, N);
   double ce[5], sd[5], cn[5], info[4];

   //--- T2 fail-fast
   {
      const int r1 = KmCalc(nullptr,N,N-1,3,KM_MEANS,TRAIN,100, ERR_AUTHOR,ce,sd,cn,info);
      const int r2 = KmCalc(c.data(),N,N-1,2,KM_MEANS,TRAIN,100, ERR_AUTHOR,ce,sd,cn,info); // k<3
      const int r3 = KmCalc(c.data(),N,N-1,6,KM_MEANS,TRAIN,100, ERR_AUTHOR,ce,sd,cn,info); // k>5
      const int r4 = KmCalc(c.data(),N,N-1,3,KM_MEANS,10,100, ERR_AUTHOR,ce,sd,cn,info);    // trainN<20
      const int r5 = KmCalc(c.data(),N,50,3,KM_MEANS,TRAIN,100, ERR_AUTHOR,ce,sd,cn,info);  // amostra nao cabe
      check(r1==-1&&r2==-1&&r3==-1&&r4==-1&&r5==-1, "T2 fail-fast em argumento invalido");
   }

   //--- T3 CRITICO: encontra os 3 patamares reais (100, 130, 160)
   {
      const int r = KmCalc(c.data(),N,N-1,3,KM_MEANS,TRAIN,100, ERR_AUTHOR,ce,sd,cn,info);
      const double esperado[3] = {100.0, 130.0, 160.0};
      double pior = 0.0;
      for(int j = 0; j < 3; ++j)
      {
         const double e = std::fabs(ce[j]-esperado[j]);
         if(e > pior) pior = e;
      }
      char d[200];
      std::snprintf(d,sizeof(d),"(centros=%.3f %.3f %.3f ; esperados 100/130/160 ; pior erro=%.4f)",
                    ce[0],ce[1],ce[2],pior);
      check(r==3 && pior < 1.0, "T3 acha os patamares reais da serie", d);
   }

   //--- T4 saida ordenada por centro crescente
   {
      KmCalc(c.data(),N,N-1,5,KM_MEANS,TRAIN,100, ERR_AUTHOR,ce,sd,cn,info);
      bool ord = true;
      for(int j = 1; j < 5; ++j)
         if(!(ce[j] != ce[j]) && !(ce[j-1] != ce[j-1]) && ce[j] < ce[j-1]) ord = false;
      char d[200];
      std::snprintf(d,sizeof(d),"(k=5: %.2f %.2f %.2f %.2f %.2f)",ce[0],ce[1],ce[2],ce[3],ce[4]);
      check(ord, "T4 clusters saem ordenados por centro", d);
   }

   //--- T5 as contagens somam exatamente a amostra de treino
   {
      KmCalc(c.data(),N,N-1,3,KM_MEANS,TRAIN,100, ERR_AUTHOR,ce,sd,cn,info);
      const double tot = cn[0]+cn[1]+cn[2];
      char d[190];
      std::snprintf(d,sizeof(d),"(%.0f + %.0f + %.0f = %.0f ; trainN=%d)",cn[0],cn[1],cn[2],tot,TRAIN);
      check((int)tot == TRAIN, "T5 as contagens somam trainN", d);
   }

   //--- T6 CRITICO: apos convergir, cada ponto esta no centro mais proximo.
   //    Reatribuimos toda a amostra aos centros devolvidos e conferimos
   //    se a contagem resultante bate com a reportada.
   {
      KmCalc(c.data(),N,N-1,3,KM_MEANS,TRAIN,100, ERR_AUTHOR,ce,sd,cn,info);
      int recount[3] = {0,0,0};
      for(int i = 1; i <= TRAIN; ++i)
      {
         const double p = c[(N-1) - i];
         int idx = 0; double best = std::fabs(p-ce[0]);
         for(int j = 1; j < 3; ++j)
         { const double d0 = std::fabs(p-ce[j]); if(d0 < best) { best = d0; idx = j; } }
         ++recount[idx];
      }
      const bool ok = (recount[0]==(int)cn[0] && recount[1]==(int)cn[1] && recount[2]==(int)cn[2]);
      char d[200];
      std::snprintf(d,sizeof(d),"(reportado %.0f/%.0f/%.0f ; reatribuido %d/%d/%d)",
                    cn[0],cn[1],cn[2],recount[0],recount[1],recount[2]);
      check(ok, "T6 cada ponto pertence ao centro mais proximo", d);
   }

   //--- T7 k-median difere de k-means quando a amostra e assimetrica
   {
      std::vector<double> a(N);
      for(int i = 0; i < N; ++i)
      {
         const int g = (i / 7) % 3;
         double base = (g==0)?100.0:(g==1)?130.0:160.0;
         if(i % 37 == 0) base += 40.0;        // outliers so para um lado
         a[i] = base + 0.5*std::sin(i*3.7);
      }
      double c1[5],s1[5],n1[5],i1[4], c2[5],s2[5],n2[5],i2[4];
      KmCalc(a.data(),N,N-1,3,KM_MEANS ,TRAIN,100, ERR_AUTHOR,c1,s1,n1,i1);
      KmCalc(a.data(),N,N-1,3,KM_MEDIAN,TRAIN,100, ERR_AUTHOR,c2,s2,n2,i2);
      double maxdif = 0.0;
      for(int j = 0; j < 3; ++j)
      { const double d0 = std::fabs(c1[j]-c2[j]); if(d0 > maxdif) maxdif = d0; }
      char d[200];
      std::snprintf(d,sizeof(d),"(means=%.2f/%.2f/%.2f  median=%.2f/%.2f/%.2f  maior dif=%.3f)",
                    c1[0],c1[1],c1[2],c2[0],c2[1],c2[2],maxdif);
      check(maxdif > 0.01, "T7 k-median != k-means com outliers", d);
   }

   //--- T8 sem estado entre chamadas
   {
      double cA[5],sA[5],nA[5],iA[4], cB[5],sB[5],nB[5],iB[4], cX[5],sX[5],nX[5],iX[4];
      std::vector<double> outra(N);
      for(int i=0;i<N;++i) outra[i] = 50.0 + 3.0*std::cos(i/5.0);
      KmCalc(c.data(),N,N-1,3,KM_MEANS,TRAIN,100, ERR_AUTHOR,cA,sA,nA,iA);
      KmCalc(outra.data(),N,N-1,4,KM_MEDIAN,200,100, ERR_AUTHOR,cX,sX,nX,iX);   // outra serie no meio
      KmCalc(c.data(),N,N-1,3,KM_MEANS,TRAIN,100, ERR_AUTHOR,cB,sB,nB,iB);
      double mx = 0.0;
      for(int j=0;j<3;++j){ const double d0=std::fabs(cA[j]-cB[j]); if(d0>mx) mx=d0; }
      char d[160];
      std::snprintf(d,sizeof(d),"(maior diferenca=%.3e)", mx);
      check(mx == 0.0, "T8 sem estado: repeticao identica", d);
   }

   //--- T9 convergencia relatada e coerente
   {
      KmCalc(c.data(),N,N-1,3,KM_MEANS,TRAIN,100, ERR_AUTHOR,ce,sd,cn,info);
      char d[190];
      std::snprintf(d,sizeof(d),"(iteracoes=%.0f convergiu=%.0f err=%.3e vazio=%.0f)",
                    info[0],info[1],info[2],info[3]);
      check(info[0] >= 1 && info[0] <= 100, "T9 relata iteracoes e convergencia", d);
   }

   //--- T10 o desvio de cada cluster cobre a dispersao real (+-1.5)
   {
      KmCalc(c.data(),N,N-1,3,KM_MEANS,TRAIN,100, ERR_AUTHOR,ce,sd,cn,info);
      bool ok = true;
      for(int j = 0; j < 3; ++j) if(!(sd[j] > 0.0 && sd[j] < 5.0)) ok = false;
      char d[190];
      std::snprintf(d,sizeof(d),"(sd=%.4f %.4f %.4f ; ruido da serie e +-1.5)",sd[0],sd[1],sd[2]);
      check(ok, "T10 desvio de cada cluster e plausivel", d);
   }

   //--- T11 com k=5 os centros se espalham pelos 3 patamares reais
   //    e comparamos os dois criterios de parada lado a lado.
   {
      double cA[5],sA[5],nA[5],iA[4], cS[5],sS[5],nS[5],iS[4];
      KmCalc(c.data(),N,N-1,5,KM_MEANS,TRAIN,100,ERR_AUTHOR,cA,sA,nA,iA);
      KmCalc(c.data(),N,N-1,5,KM_MEANS,TRAIN,100,ERR_STABLE,cS,sS,nS,iS);
      std::printf("       autor  k=5: %.2f %.2f %.2f %.2f %.2f  (%.0f iter)\n",
                  cA[0],cA[1],cA[2],cA[3],cA[4],iA[0]);
      std::printf("       strict k=5: %.2f %.2f %.2f %.2f %.2f  (%.0f iter)\n",
                  cS[0],cS[1],cS[2],cS[3],cS[4],iS[0]);
      int p100=0,p130=0,p160=0;
      for(int j=0;j<5;++j)
      {
         if(cA[j]!=cA[j]) continue;
         if(std::fabs(cA[j]-100.0)<4.0) ++p100;
         if(std::fabs(cA[j]-130.0)<4.0) ++p130;
         if(std::fabs(cA[j]-160.0)<4.0) ++p160;
      }
      double dif=0.0;
      for(int j=0;j<5;++j)
      { if(cA[j]==cA[j] && cS[j]==cS[j]) { const double d0=std::fabs(cA[j]-cS[j]); if(d0>dif) dif=d0; } }
      char d[210];
      std::snprintf(d,sizeof(d),"(cobre 100/130/160: %d/%d/%d ; autor vs strict diferem em %.4f)",
                    p100,p130,p160,dif);
      check(p100>0 && p130>0 && p160>0, "T11 k=5 cobre os 3 patamares reais", d);
   }

   //--- T12 o padrao continua FIEL ao autor (nao \"consertamos\" sem pedir)
   {
      double cA[5],sA[5],nA[5],iA[4];
      const int r = KmCalc(c.data(),N,N-1,3,KM_MEANS,TRAIN,100,ERR_AUTHOR,cA,sA,nA,iA);
      char d[190];
      std::snprintf(d,sizeof(d),"(k=3 modo autor: %.3f %.3f %.3f)",cA[0],cA[1],cA[2]);
      check(r==3 && std::fabs(cA[0]-100.0)<1.0, "T12 modo autor segue sendo o padrao", d);
   }

   FreeLibrary(hm);
   std::printf("\n%s  (%d falha(s))\n", g_fail==0?"TODOS OS TESTES PASSARAM":"TESTES FALHARAM", g_fail);
   return g_fail==0?0:1;
}
