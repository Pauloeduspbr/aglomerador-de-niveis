//+------------------------------------------------------------------+
//| kmeans_sr.cpp                                                    |
//| Porte C++ do "Support & Resistance AI (K means/median)"          |
//| (c) ThinkLogicAI — MPL-2.0                                       |
//|                                                                  |
//| Mapa Pine -> C++ (linhas do source.pine):                        |
//|   46-49    euc_dist          -> fabs(p-q) (sqrt(pow(d,2)) == |d|)|
//|   51-56    subtract_array    -> sum_diff()                       |
//|   58-65    center_method     -> center()                         |
//|   67-77    sd_method         -> spread()                         |
//|   81-122   vector_params     -> embutido no laco                 |
//|   126-173  laco de clustering-> KmCalculate()                    |
//| As particularidades preservadas estao documentadas no .h.        |
//+------------------------------------------------------------------+
#include "kmeans_sr.h"
#include <cmath>
#include <vector>
#include <algorithm>
#include <limits>

namespace {

const double NA = std::numeric_limits<double>::quiet_NaN();
inline bool isna(double v) { return v != v; }

//--- Pine center_method (linhas 58-65)
double center(std::vector<double> &v, int method)
{
   const int n = (int)v.size();
   if(n == 0) return NA;                     // Pine: array.avg de vazio = na

   if(method == KM_METHOD_MEANS)
   {
      double s = 0.0;
      for(int i = 0; i < n; ++i) s += v[i];
      return s / n;
   }

   //--- mediana: ordena e pega o centro. Para tamanho PAR usamos a
   //    media dos dois centrais (convencao estatistica) — ver a
   //    "decisao declarada" no .h.
   std::vector<double> t(v);
   std::sort(t.begin(), t.end());
   if(n % 2 == 1) return t[n/2];
   return (t[n/2 - 1] + t[n/2]) / 2.0;
}

//--- Pine sd_method (linhas 67-77). O ramo array.stdev e codigo morto
//    por causa do bug de capitalizacao (particularidade 2 do .h),
//    entao so o calculo manual importa.
double spread(const std::vector<double> &v, double mu, int ddof)
{
   const int n = (int)v.size();
   if(n == 0 || isna(mu)) return 0.0;        // Pine: sum_dif fica em 0.0
   const int denom = n - ddof;
   if(denom <= 0) return 0.0;
   double acc = 0.0;
   for(int i = 0; i < n; ++i) acc += (v[i]-mu)*(v[i]-mu);
   return std::sqrt(acc / denom);
}

//--- Pine subtract_array (linhas 51-56): SOMA das diferencas.
//    Nao e a soma dos quadrados — ver particularidade 1 no .h.
double sum_diff(const std::vector<double> &a, const std::vector<double> &b)
{
   double s = 0.0;
   const int n = (int)std::min(a.size(), b.size());
   for(int i = 0; i < n; ++i)
   {
      if(isna(a[i]) || isna(b[i])) return NA;
      s += a[i] - b[i];
   }
   return s;
}

} // namespace

//+------------------------------------------------------------------+
int __stdcall KmVersion(void) { return KM_ABI_VERSION; }

//+------------------------------------------------------------------+
int __stdcall KmCalculate(
   const double *close, int size, int atBar,
   int k, int method, int trainN, int maxIter, int errMode,
   double *centers, double *sds, double *counts, double *info)
{
   if(close == nullptr)                        return -1;
   if(k < 3 || k > KM_MAX_K)                   return -1;   // Pine minval/maxval
   if(trainN < 20 || trainN > 1000)            return -1;   // Pine minval/maxval
   if(method != KM_METHOD_MEANS && method != KM_METHOD_MEDIAN) return -1;
   if(maxIter < 1 || maxIter > 10000)          return -1;
   if(errMode != KM_ERR_STABLE && errMode != KM_ERR_AUTHOR) return -1;
   if(size <= 0 || atBar < 0 || atBar >= size) return -1;
   if(atBar - trainN < 0)                      return -1;   // amostra nao cabe

   //--- x[i] do Pine = close[atBar - i]
   #define X(i) close[atBar - (i)]

   //--- Pine 128-129: centros iniciais espalhados pela amostra.
   //    O `i/k` e FLOAT (ver particularidade 3 no .h).
   std::vector<double> clust(k, 0.0);
   for(int i = 0; i < k; ++i)
   {
      const int idx = (i == 0)
                    ? (int)std::floor(trainN * 0.02)
                    : (int)std::floor(trainN * ((double)i / (double)k));
      clust[i] = X(idx);
   }

   std::vector<double> sd(k, 0.0), cnt(k, 0.0);
   std::vector< std::vector<double> > bucket(k);
   //--- KM_ERR_STABLE: guarda a que cluster cada ponto foi parar
   std::vector<int> assign(trainN + 1, -1), prevAssign(trainN + 1, -2);

   double err  = 100.0;                      // Pine 127
   int    iter = 0;
   bool   converged = false;
   bool   empty = false;

   //--- Pine 132: `while err > .01`, aqui com teto de seguranca
   while(err > 0.01 && iter < maxIter)
   {
      ++iter;
      for(int j = 0; j < k; ++j) bucket[j].clear();

      //--- Pine 140-165: cada fechamento vai para o centro mais proximo
      for(int i = 1; i <= trainN; ++i)
      {
         const double p = X(i);
         int    idx  = -1;
         double best = 1000000.0;            // Pine: dist = 1000000.00
         for(int j = 0; j < k; ++j)
         {
            if(isna(clust[j])) continue;
            const double d = std::fabs(p - clust[j]);   // euc_dist 1D
            if(d < best) { best = d; idx = j; }
         }
         if(idx >= 0) bucket[idx].push_back(p);
         assign[i] = idx;
      }

      //--- Pine 167: vector_params
      std::vector<double> mu(k, NA);
      empty = false;
      for(int j = 0; j < k; ++j)
      {
         mu[j]  = center(bucket[j], method);
         sd[j]  = spread(bucket[j], mu[j], 0);
         cnt[j] = (double)bucket[j].size();
         if(bucket[j].empty()) empty = true;
      }

      //--- Pine 168: (soma das diferencas)^2, com o clust ANTIGO.
      if(errMode == KM_ERR_STABLE)
      {
         //--- criterio classico: acabou quando ninguem trocou de cluster.
         //    Independe da escala do instrumento (ver "defeito de
         //    escala" no .h).
         bool mudou = false;
         for(int i = 1; i <= trainN; ++i)
            if(assign[i] != prevAssign[i]) { mudou = true; break; }
         err = mudou ? 100.0 : 0.0;
         prevAssign = assign;
      }
      else
      {
         const double d = sum_diff(clust, mu);
         err = isna(d) ? NA : d * d;
      }

      //--- Pine 169-173: adota os novos centros
      for(int j = 0; j < k; ++j) clust[j] = mu[j];

      if(isna(err)) break;                    // `while na > .01` e falso no Pine
   }
   converged = (!isna(err) && err <= 0.01);

   //--- ordena por centro crescente para o nivel 1 ser sempre o mais
   //    baixo (o Pine nao ordena; ver nota no .h)
   {
      std::vector<int> ord(k);
      for(int j = 0; j < k; ++j) ord[j] = j;
      std::sort(ord.begin(), ord.end(), [&](int a, int b) {
         const bool na_a = isna(clust[a]), na_b = isna(clust[b]);
         if(na_a != na_b) return !na_a;       // NaN por ultimo
         if(na_a && na_b) return a < b;
         return clust[a] < clust[b];
      });
      std::vector<double> c2(k), s2(k), n2(k);
      for(int j = 0; j < k; ++j)
      { c2[j]=clust[ord[j]]; s2[j]=sd[ord[j]]; n2[j]=cnt[ord[j]]; }
      clust = c2; sd = s2; cnt = n2;
   }

   if(centers) for(int j = 0; j < k; ++j) centers[j] = clust[j];
   if(sds)     for(int j = 0; j < k; ++j) sds[j]     = sd[j];
   if(counts)  for(int j = 0; j < k; ++j) counts[j]  = cnt[j];
   if(info)
   {
      info[0] = (double)iter;
      info[1] = converged ? 1.0 : 0.0;
      info[2] = isna(err) ? NA : err;
      info[3] = empty ? 1.0 : 0.0;
   }

   #undef X
   return k;
}
