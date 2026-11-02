// S3TC block quantizer (s3tc.lib, S3 Inc.; compiled into LS3DF.dll). The file name follows LS3D's
// S3_quant.obj. The library is C, built with VC6 SP3 (/O2), not with the engine's compiler.
// Names of the static functions and of their static locals: S3's own s3tc.lib of 1998; parameter types:
// NVIDIA's build of 2003 (docs/references.md, "s3tc"). The names of the other locals and of the macros are ours.

#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "S3_quant.h"

                              //twice the smaller of x and y, without branches
#define MIN2(x, y)            ((x) + (y) - fabs((x) - (y)))

                              //v clamped to [lo, hi] (lo <= hi), without branches; CLAMP0: 0 clamped
#define CLAMP(v, lo, hi)      (((fabs((lo) - (v)) + (lo)) + ((hi) - fabs((hi) - (v)))) * 0.5)
#define CLAMP0(lo, hi)        (((fabs(lo) + (lo)) + ((hi) - fabs(hi))) * 0.5)
                              //error of point k/3 (3 colors) or k/4 (4 colors) with its best color, times 4,
                              // for the channel combination e0, e1, e2 of roundMult
#define SUM(k)                (e2[k] + e1[k] + e0[k])
#define POINT3_ERR(k)         a = SUM(k); b = SUM((k) + 1); m01 = MIN2(a, b); a = 2.0*SUM((k) + 2); err += MIN2(a, m01)

//----------------------------
                              //the 4-color case of POINT3_ERR; a function, not a macro: its parameters and
                              // locals give LS3DF's operand orders (VC6's symbol numbering)
static __inline double Point4Err(const double *e0, const double *e1, const double *e2, int k){

   double a, b, m01;

   a = SUM(k);
   b = SUM(k + 1);
   m01 = MIN2(a, b);
   a = SUM(k + 2);
   b = SUM(k + 3);
   a = MIN2(a, b);
   return MIN2(a, m01);
}

                              //end values (shifted to 8 bits) that give an 8-bit value with an interpolation
                              // mode; the pair with the smallest difference
struct S_single_match{
   char valid;
   unsigned char end[2];
};

//----------------------------

static void getAxis(int num_points, double (*points)[3], double axis[]);
static void getDiameter(int num_points, double (*points)[3], double axis[]);
static void sortProjection(int num_points, double (*points)[3], double axis[], int order[], int last_of_equal);
static int sameOrder(int count, int a[], int b[]);
static double search43Mult(int *num_colors, int num_points, double (*points)[3], double *weights, int order[],
   double ends[][3], double sum[]);
static double searchClipped43Mult(int *num_colors, int num_points, double (*points)[3], double *weights, int order[],
   double range[][3], double ends[][3], double sum[]);
static double allSame(int *num_colors, int num_points, double (*points)[3], double scale[], int ends[][3],
   int indices[]);
static double mapAndRoundMult(int *num_colors, int num_modes, int num_points, double (*points)[3], double *weights,
   double scale[], double ends_in[][3], int ends[][3], int indices[]);
static double roundMult(int num_colors, int num_points, double (*points)[3], double *weights, double scale[],
   double ends_in[][3], int ends[][3], int indices[]);
static double quantizeAlpha(int num_colors, int num_points, double values[], int ends[], int indices[]);

//----------------------------
                              //unique colors, the 2 sort/split passes (ring of the last 16 sort orders: stop
                              // when an order repeats), a clamped pass if the ends are out of range, mapAndRoundMult
// LS3DF 0x100820e0
void CodeRGBBlock(struct S_rgb_block *block){

   static double nRec;        //1 / number of points
   static double weight[3];   //weight of each channel
                              //the points, weighted
   static double q[MAX_BLOCK_POINTS][3];
   static double gC[3];       //their mean
                              //the points, centered
   static double qC[MAX_BLOCK_POINTS][3];
   static double range[2][3]; //0 and the weight, centered
                              //the different points
   static double qNoRep[MAX_BLOCK_POINTS][3];
                              //the different points centered, times their weight
   static double qCNoRep[MAX_BLOCK_POINTS][3];
                              //weight of each different point
   static double pMult[MAX_BLOCK_POINTS];
   static double axis[3];
   static double e[2];        //error of the 2 split passes
                              //end colors of the 2 passes
   static double endPointOut[2][2][3];

   int all_same = 1;
   int n, c, i, j, num_unique, k, s, best, stable, found, wrapped, tries, outside;
   double num_d;
   int nc[2];
   int fit_indices[MAX_BLOCK_POINTS];
   int point_unique[MAX_BLOCK_POINTS];
   int split_order[2][MAX_BLOCK_POINTS];
   int orders[16][MAX_BLOCK_POINTS];

   if(!block || !(n = block->num_points))
      return;
   num_d = n;
   nRec = 1.0 / num_d;
   for(c = 0; c < 3; c++)
      weight[c] = (block->weights[c] < 0.0) ? 0.0 : block->weights[c];
   for(c = 0; c < 3; c++){
      gC[c] = 0.0;
      for(i = 0; i < n; i++){
         all_same &= (fabs(block->points[i][c] - block->points[0][c]) < 1.0/2048.0);
         q[i][c] = block->points[i][c] * weight[c];
         gC[c] += q[i][c];
      }
   }
   if(all_same){
      nc[0] = block->num_colors;
      allSame(&nc[0], n, q, weight, block->ends, block->indices);
      block->out_colors = nc[0];
      return;
   }
   for(c = 0; c < 3; c++){
      gC[c] /= num_d;
      for(i = 0; i < n; i++)
         qC[i][c] = q[i][c] - gC[c];
      range[0][c] = -gC[c];
      range[1][c] = weight[c] - gC[c];
   }
   num_unique = 0;
   for(i = 0; i < n; i++){
      for(j = 0; j < num_unique; j++)
         if(qNoRep[j][0] == q[i][0] && qNoRep[j][1] == q[i][1] &&
            qNoRep[j][2] == q[i][2])
            break;
      if(j == num_unique){
         qNoRep[j][0] = q[i][0];
         qNoRep[j][1] = q[i][1];
         qNoRep[j][2] = q[i][2];
         pMult[j] = 1.0;
         num_unique++;
         qCNoRep[j][0] = qC[i][0];
         qCNoRep[j][1] = qC[i][1];
         qCNoRep[j][2] = qC[i][2];
      }else{
         qCNoRep[j][0] += qC[i][0];
         qCNoRep[j][1] += qC[i][1];
         qCNoRep[j][2] += qC[i][2];
         pMult[j] += 1.0;
      }
      point_unique[i] = j;
   }
   for(j = 0; j < num_unique; j++){
      pMult[j] = nRec * pMult[j];
      qCNoRep[j][0] = nRec * qCNoRep[j][0];
      qCNoRep[j][1] = nRec * qCNoRep[j][1];
      qCNoRep[j][2] = nRec * qCNoRep[j][2];
   }
   if(num_unique == 2){
      block->out_colors = num_unique;
      mapAndRoundMult(&block->out_colors, block->num_colors, num_unique, qNoRep, pMult, weight,
         qNoRep, block->ends, fit_indices);
      for(i = 0; i < n; i++)
         block->indices[i] = fit_indices[point_unique[i]];
      return;
   }
   k = 0;
   wrapped = 0;
   getAxis(n, qC, axis);
   sortProjection(num_unique, qNoRep, axis, orders[k], 0);
   for(s = 0; s < 2; s++){
      tries = 16;
      do{
         nc[s] = block->num_colors - 1;
                              //the first try of the second pass starts from the farthest pair
         if(s + tries - 1 != 16){
            e[s] = search43Mult(&nc[s], num_unique, qCNoRep, pMult, orders[k], endPointOut[s],
               axis);
            best = s;
         }else
            getDiameter(num_unique, qNoRep, axis);
         k = (k + 1) % 16;
         wrapped |= (k == 0);
         for(stable = 0; stable < 2; stable++){
            sortProjection(num_unique, qNoRep, axis, orders[k], stable);
            for(j = k - 1; j >= 0; j--)
               if((found = sameOrder(num_unique, orders[j], orders[k])) != 0)
                  break;
            if(!found && wrapped)
               for(j = k + 1; j < 16; j++)
                  if((found = sameOrder(num_unique, orders[j], orders[k])) != 0)
                     break;
            if(!found || !tries)
               break;
         }
      }while(tries-- && !found);
      for(i = 0; i < num_unique; i++)
         split_order[s][i] = orders[k][i];
   }
   if(best == 1)
      best = (e[0] < e[1]) ? 0 : 1;
   outside = 0;
   for(s = 0; s < 2; s++)
      for(c = 0; c < 3; c++)
         outside = (outside || endPointOut[best][s][c] < range[0][c] || endPointOut[best][s][c] > range[1][c]);
   if(outside){
      for(i = 0; i < num_unique; i++)
         orders[0][i] = split_order[best][i];
      tries = 8;
      wrapped = 0;
      k = 0;
      do{
         nc[best] = block->num_colors - 1;
         e[best] = searchClipped43Mult(&nc[best], num_unique, qCNoRep, pMult, orders[k],
            range, endPointOut[best], axis);
         k = (k + 1) % 16;
         wrapped |= (k == 0);
         for(stable = 0; stable < 2; stable++){
            sortProjection(num_unique, qNoRep, axis, orders[k], stable);
            for(j = k - 1; j >= 0; j--)
               if((found = sameOrder(num_unique, orders[j], orders[k])) != 0)
                  break;
            if(!found && wrapped)
               for(j = k + 1; j < 16; j++)
                  if((found = sameOrder(num_unique, orders[j], orders[k])) != 0)
                     break;
            if(!found)
               break;
         }
      }while(tries-- && !found);
   }
   for(i = 0; i < 2; i++)
      for(c = 0; c < 3; c++)
         endPointOut[1 - best][i][c] = endPointOut[best][i][c] + gC[c];
   block->out_colors = nc[best] + 1;
   mapAndRoundMult(&block->out_colors, block->num_colors, num_unique, qNoRep, pMult, weight,
      endPointOut[1 - best], block->ends, fit_indices);
   for(i = 0; i < n; i++)
      block->indices[i] = fit_indices[point_unique[i]];
}

//----------------------------
                              //main axis of the points: eigenvector of the largest eigenvalue of their
                              // covariance, found by squaring the matrix (power iteration)
//not 100%: one dec eax at another place. The parentheses in the s[0][2] line load the operands of
// x*z and y*z in LS3DF's order; without them (or with +=) the other operand comes first
// LS3DF 0x10082a20
static void getAxis(int num_points, double (*points)[3], double axis[]){

   static double s[3][3];     //covariance of the points (upper triangle), then its powers
   static double t[3][3];     //s squared (upper triangle)
   static double sp;          //trace of s
   static double f;

   int i, j, k, iter, step;
   double scale;

   s[0][0] = s[0][1] = s[0][2] = s[1][1] = s[1][2] = s[2][2] = 0.0;
   for(i = 0; i < num_points; i++){
      s[0][0] += points[i][0]*points[i][0];
      s[0][1] += points[i][1]*points[i][0];
      s[0][2] = s[0][2] + (points[i][0]*points[i][2]);
      s[1][1] += points[i][1]*points[i][1];
      s[1][2] += points[i][1]*points[i][2];
      s[2][2] += points[i][2]*points[i][2];
   }
   for(iter = 0; iter < 3; iter++){
                              //keep the values in range
      sp = s[0][0] + s[1][1] + s[2][2];
      scale = 3.5 / sp;
      for(i = 0; i < 3; i++)
         for(j = i; j < 3; j++)
            s[i][j] *= scale;
                              //s = s^16
      for(step = 0; step < 4; step++){
         t[0][0] = s[0][0]*s[0][0] + s[0][1]*s[0][1] + s[0][2]*s[0][2];
         t[0][1] = (s[0][0] + s[1][1])*s[0][1] + s[0][2]*s[1][2];
         t[0][2] = (s[0][0] + s[2][2])*s[0][2] + s[0][1]*s[1][2];
         t[1][1] = s[0][1]*s[0][1] + s[1][1]*s[1][1] + s[1][2]*s[1][2];
         t[1][2] = (s[1][1] + s[2][2])*s[1][2] + s[0][1]*s[0][2];
         t[2][2] = s[0][2]*s[0][2] + s[1][2]*s[1][2] + s[2][2]*s[2][2];

         s[0][0] = t[0][0]*t[0][0] + t[0][1]*t[0][1] + t[0][2]*t[0][2];
         s[0][1] = (t[0][0] + t[1][1])*t[0][1] + t[0][2]*t[1][2];
         s[0][2] = (t[0][0] + t[2][2])*t[0][2] + t[0][1]*t[1][2];
         s[1][1] = t[0][1]*t[0][1] + t[1][1]*t[1][1] + t[1][2]*t[1][2];
         s[1][2] = (t[1][1] + t[2][2])*t[1][2] + t[0][1]*t[0][2];
         s[2][2] = t[0][2]*t[0][2] + t[1][2]*t[1][2] + t[2][2]*t[2][2];
      }
   }
                              //row (column) of the largest diagonal element, normalized
   if(s[0][0] > s[1][1])
      k = (s[0][0] > s[2][2]) ? 0 : 2;
   else
      k = (s[1][1] > s[2][2]) ? 1 : 2;
   f = 1.0 / sqrt(s[k][k]);
   for(i = 0; i < k; i++)
      axis[i] = f * t[i][k];
   for(; i < 3; i++)
      axis[i] = f * t[k][i];
}

//----------------------------
                              //unit vector from the nearer to the farther point of the two points with the
                              // largest distance
// LS3DF 0x10082e30
static void getDiameter(int num_points, double (*points)[3], double axis[]){

   static double dia;
   static double tmpDia;

   int i, j, best_i, best_j;
   double dx, dy, dz;

   dia = 0.0;
   for(i = 0; i < num_points; i++){
      for(j = i; j < num_points; j++){
         dx = points[i][0] - points[j][0];
         dy = points[i][1] - points[j][1];
         dz = points[i][2] - points[j][2];
         tmpDia = dx*dx + dy*dy + dz*dz;
         if(tmpDia > dia){
            dia = tmpDia;
            best_i = i;
            best_j = j;
         }
      }
   }
   dia = 1.0 / sqrt(dia);
   axis[0] = (points[best_i][0] - points[best_j][0]) * dia;
   axis[1] = (points[best_i][1] - points[best_j][1]) * dia;
   axis[2] = (points[best_i][2] - points[best_j][2]) * dia;
}

//----------------------------
                              //indices of the points sorted by their projection on axis (ascending); with
                              // 'last_of_equal', the last of equal points comes first
// LS3DF 0x10082f40
static void sortProjection(int num_points, double (*points)[3], double axis[], int order[], int last_of_equal){

   static double projection[MAX_BLOCK_POINTS];

   int is_free[MAX_BLOCK_POINTS];
   int i, k, best;

   for(i = 0; i < num_points; i++){
                              //this grouping gives LS3DF's operand order
      projection[i] = points[i][1]*axis[1] + (points[i][0]*axis[0] + points[i][2]*axis[2]);
      is_free[i] = 1;
   }
   if(last_of_equal){
      for(k = 0; k < num_points; k++){
         for(i = 0; i < num_points; i++)
            if(is_free[i])
               break;
         best = i;
         for(i++; i < num_points; i++)
            if(is_free[i] && projection[i] <= projection[best])
               best = i;
         is_free[best] = 0;
         order[k] = best;
      }
   }else{
      for(k = 0; k < num_points; k++){
         for(i = 0; i < num_points; i++)
            if(is_free[i])
               break;
         best = i;
         for(i++; i < num_points; i++)
            if(is_free[i] && projection[i] < projection[best])
               best = i;
         is_free[best] = 0;
         order[k] = best;
      }
   }
}

//----------------------------
                              //1 if b is the same as a or a reversed
// LS3DF 0x100830c0
static int sameOrder(int count, int a[], int b[]){

   int i;

   for(i = 0; i < count; i++)
      if(a[i] != b[i])
         break;
   if(i < count){
      for(i = 0; i < count; i++)
         if(a[i] != b[count - 1 - i])
            break;
   }
   return (i == count);
}

//----------------------------
                              //best split of the points (sorted by 'order') into 4 clusters (with
                              // *num_colors < 3 into 2 clusters at most); returns the error measure and
                              // writes the 2 end colors and the sum of the cluster colors; *num_colors gets
                              // the number of clusters used
//not 100%: loop 2 of the num_changes == 1 case sets its counter before its pointer (LS3DF: the pointer
// first), and m and the &best[m] pointer of the cluster loop have swapped stack slots. Same logic
// LS3DF 0x10083130
static double search43Mult(int *num_colors, int num_points, double (*points)[3], double *weights, int order[],
   double ends[][3], double sum[]){

                              //the points in sort order
   static double qs[MAX_BLOCK_POINTS][3];
                              //their weights
   static double mult[MAX_BLOCK_POINTS];
                              //running sums of the clusters for the 3 split levels
   static double kq[3][3];
   static double k2[3];
   static double sK[3];
                              //best ratio found; never reset, so it carries over from the previous calls
   static double numer;
   static double denom = 1.0;

   int i, j, k, m, start, num_changes, num_used;
   int best[4];
   int *p;
   unsigned u;
   double val, sq_sum, a, b;

   for(i = 0; i < num_points; i++){
      for(j = 0; j < 3; j++){
         qs[i][j] = points[order[i]][j];
         mult[i] = weights[order[i]];
      }
   }
   kq[2][0] = kq[2][1] = kq[2][2] = k2[2] = sK[2] =
      kq[1][0] = kq[1][1] = kq[1][2] = k2[1] = sK[1] =
      kq[0][0] = kq[0][1] = kq[0][2] = k2[0] = sK[0] = 0.0;
                              //i, j, k: first point of clusters 1, 2 and 3; the sums of level 2 are those
                              // of the points from k on
   i = num_points;
   for(;;){
      j = num_points;
      for(;;){
         k = num_points;
         for(;;){
            val = -kq[2][0]*kq[2][0] - kq[2][1]*kq[2][1] -
               kq[2][2]*kq[2][2];
            if(numer*k2[2] >= val*denom){
               numer = val;
               denom = k2[2];
               best[0] = i;
               best[1] = j;
               best[2] = k;
            }
            if(--k < j || *num_colors < 3)
               break;
            kq[2][0] += qs[k][0];
            kq[2][1] += qs[k][1];
            kq[2][2] += qs[k][2];
            k2[2] += (5.0 - 2.0*sK[2] - mult[k]) * mult[k];
            sK[2] += mult[k];
         }
         if(--j < i)
            break;
         kq[2][0] = kq[1][0] += qs[j][0];
         kq[2][1] = kq[1][1] += qs[j][1];
         kq[2][2] = kq[1][2] += qs[j][2];
         k2[2] = k2[1] += (3.0 - 2.0*sK[1] - mult[j]) * mult[j];
         sK[2] = sK[1] += mult[j];
      }
      if(--i < 1)
         break;
      kq[2][0] = kq[1][0] = kq[0][0] += qs[i][0];
      kq[2][1] = kq[1][1] = kq[0][1] += qs[i][1];
      kq[2][2] = kq[1][2] = kq[0][2] += qs[i][2];
      k2[2] = k2[1] = k2[0] +=
         (1.0 - 2.0*sK[0] - mult[i]) * mult[i];
      sK[2] = sK[1] = sK[0] += mult[i];
   }
   best[3] = num_points;
   num_changes = (best[0] != best[1]) + (best[1] != best[2]) + (best[2] != best[3]);
                              //one change: border 0 also ends cluster 1 (clusters 0 and 2, or 0 and 3); the
                              // tests are always true here. A guess that gives LS3DF's two loops: VC6 drops
                              // such tests only after it has built the loops (docs/codegen.md)
   if(num_changes == 1){
      for(m = num_changes, u = 2; u > 0 && m + num_changes - 1 == m; u--, m--)
         ;
      for(p = &best[1], u = num_changes; u > 0 && p - best == (p - best) * num_changes; u--, p++)
         *p = p[-1];
   }
                              //sums of the clusters weighted by the cluster index
   kq[2][0] = kq[2][1] = kq[2][2] = sK[2] = sq_sum = 0.0;
   for(m = 0, start = 0, num_used = 0; m < 4; m++){
      for(; start < best[m]; start++){
         sK[2] += mult[start]*m;
         sq_sum += mult[start]*m*m;
         kq[2][0] += m*qs[start][0];
         kq[2][1] += m*qs[start][1];
         kq[2][2] += m*qs[start][2];
      }
      num_used += (best[m] != num_points);
   }
   k2[2] = sq_sum - sK[2]*sK[2];
   a = -sK[2];
   b = num_used - sK[2];
   val = -kq[2][0]*kq[2][0] - kq[2][1]*kq[2][1] - kq[2][2]*kq[2][2];
   for(m = 0; m < 3; m++){
      ends[0][m] = a*kq[2][m] / k2[2];
      ends[1][m] = b*kq[2][m] / k2[2];
      sum[m] = kq[2][m];
   }
   *num_colors = (num_changes == 1) ? 1 : num_used;
   return val / k2[2];
}

//----------------------------
                              //search43Mult with the end colors clamped to range[0]..range[1] (per channel)
//not 100%: the registers of the num_changes sum and of the cluster loop; the factor order of k2[2]*fh*fh in
// the search loop (we: fh*fh*k2[2]), the operand order of scale*k2[2] in the return, the register order in
// the sum[] copy; stack slots and frame size (ours 8 bytes more): LS3DF gives the search loop and the last
// part their own slots for a, b, aa, ... Same logic, but the other order of k2[2]*fh*fh can round
// differently in the last bit
// LS3DF 0x10083820
static double searchClipped43Mult(int *num_colors, int num_points, double (*points)[3], double *weights, int order[],
   double range[][3], double ends[][3], double sum[]){

                              //the points in sort order
   static double qs[MAX_BLOCK_POINTS][3];
                              //their weights
   static double mult[MAX_BLOCK_POINTS];
                              //running sums of the clusters for the 3 split levels
   static double kq[3][3];
   static double k2[3];
   static double sK[3];
                              //best ratio found; never reset, so it carries over from the previous calls
   static double numer;
   static double denom = 1.0;

   int i, j, k, m, start, num_changes, num_used;
   int best[4];
   int *p;
   unsigned u;
   double a, b, aa, ab, bb, det, scale, err_sum, sq_sum;

   num_used = 0;
   for(i = 0; i < num_points; i++){
      for(j = 0; j < 3; j++){
         qs[i][j] = points[order[i]][j];
         mult[i] = weights[order[i]];
      }
   }
   kq[2][0] = kq[2][1] = kq[2][2] = k2[2] = sK[2] =
      kq[1][0] = kq[1][1] = kq[1][2] = k2[1] = sK[1] =
      kq[0][0] = kq[0][1] = kq[0][2] = k2[0] = sK[0] = 0.0;
                              //as in search43Mult; num_used: number of the last cluster with points
   i = num_points;
   for(;;){
      j = num_points;
      for(;;){
         k = num_points;
         for(;;){
            double a, b, aa, ab, bb, det, scale, err_sum;

            a = -sK[2];
            b = num_used - sK[2];
            aa = a*a + k2[2];
            ab = b*a + k2[2];
            bb = b*b + k2[2];
            det = bb*aa;
            scale = (double)num_used*num_used*k2[2]*det*det;
            err_sum = 0.0;
            for(m = 0; m < 3; m++){
               double p0, p1, q, r, lo0, hi0, lo1, hi1, z, g, gab, h, f, fh, d;

               p0 = k2[2]*range[0][m];
               p1 = k2[2]*range[1][m];
               q = a*kq[2][m];
               r = b*kq[2][m];
               lo0 = p0 - q;
               hi0 = p1 - q;
               lo1 = (p0 - r)*aa;
               hi1 = (p1 - r)*aa;
               z = CLAMP0(lo0, hi0)*ab;
               lo0 *= det;
               hi0 *= det;
               g = CLAMP(z, lo1, hi1);
               gab = g*ab;
               h = g*bb;
               f = CLAMP(gab, lo0, hi0);
               fh = f - h;
               d = h*a - f*b;
               err_sum += d*d + k2[2]*fh*fh - kq[2][m]*kq[2][m]*scale;
            }
            scale = k2[2]*scale;
            if(numer*scale >= err_sum*denom){
               numer = err_sum;
               denom = scale;
               best[0] = i;
               best[1] = j;
               best[2] = k;
            }
            if(--k < j || *num_colors < 3)
               break;
            num_used = 3;
            kq[2][0] += qs[k][0];
            kq[2][1] += qs[k][1];
            kq[2][2] += qs[k][2];
            k2[2] += (5.0 - 2.0*sK[2] - mult[k]) * mult[k];
            sK[2] += mult[k];
         }
         if(--j < i)
            break;
         num_used = 2;
         kq[2][0] = kq[1][0] += qs[j][0];
         kq[2][1] = kq[1][1] += qs[j][1];
         kq[2][2] = kq[1][2] += qs[j][2];
         k2[2] = k2[1] += (3.0 - 2.0*sK[1] - mult[j]) * mult[j];
         sK[2] = sK[1] += mult[j];
      }
      if(--i < 1)
         break;
      num_used = 1;
      kq[2][0] = kq[1][0] = kq[0][0] += qs[i][0];
      kq[2][1] = kq[1][1] = kq[0][1] += qs[i][1];
      kq[2][2] = kq[1][2] = kq[0][2] += qs[i][2];
      k2[2] = k2[1] = k2[0] +=
         (1.0 - 2.0*sK[0] - mult[i]) * mult[i];
      sK[2] = sK[1] = sK[0] += mult[i];
   }
   best[3] = num_points;
   num_changes = (best[1] != best[2]) + (best[2] != best[3]) + (best[0] != best[1]);
                              //one change: border 0 also ends cluster 1 (clusters 0 and 2, or 0 and 3); the
                              // tests are always true here. A guess that gives LS3DF's two loops: VC6 drops
                              // such tests only after it has built the loops (docs/codegen.md)
   if(num_changes == 1){
      for(m = num_changes, u = 2; u > 0 && m + num_changes - 1 == m; u--, m--)
         ;
      for(p = &best[1], u = num_changes; u > 0 && p - best == (p - best) * num_changes; u--, p++)
         *p = p[-1];
   }
   kq[2][0] = kq[2][1] = kq[2][2] = sK[2] = sq_sum = 0.0;
   for(m = 0, start = 0, num_used = 0; m < 4; m++){
      for(; start < best[m]; start++){
         sK[2] = sK[2] + (mult[start]*m);
         sq_sum = sq_sum + (mult[start]*m*m);
         kq[2][0] += m*qs[start][0];
         kq[2][1] += m*qs[start][1];
         kq[2][2] += m*qs[start][2];
      }
      num_used += (best[m] != num_points);
   }
   k2[2] = sq_sum - sK[2]*sK[2];
   a = -sK[2];
   b = num_used - sK[2];
   aa = a*a + k2[2];
   ab = b*a + k2[2];
   bb = b*b + k2[2];
   det = bb*aa;
   scale = (double)num_used*num_used*det*det;
   scale *= k2[2];
   err_sum = 0.0;
   for(m = 0; m < 3; m++){
      double p0, p1, q, r, lo0, hi0, lo1, hi1, z, g, gab, h, f, fh, d;

      p0 = k2[2]*range[0][m];
      p1 = k2[2]*range[1][m];
      q = a*kq[2][m];
      r = b*kq[2][m];
      lo0 = p0 - q;
      hi0 = p1 - q;
      lo1 = (p0 - r)*aa;
      hi1 = (p1 - r)*aa;
      z = CLAMP0(lo0, hi0)*ab;
      lo0 *= det;
      hi0 *= det;
      g = CLAMP(z, lo1, hi1);
      gab = g*ab;
      h = g*bb;
      f = CLAMP(gab, lo0, hi0);
      fh = f - h;
      d = h*a - f*b;
      err_sum += d*d + fh*fh*k2[2] - kq[2][m]*kq[2][m]*scale;
      ends[0][m] = (f/det + a*kq[2][m]) / k2[2];
      ends[1][m] = (b*kq[2][m] + h/det) / k2[2];
      sum[m] = kq[2][m];
   }
   *num_colors = (num_changes == 1) ? 1 : num_used;
   return err_sum / (scale*k2[2]);
}

//----------------------------
                              //end colors for a block of one color (all points are points[0]): for each
                              // interpolation mode allowed by *num_colors the best 565 end values per channel;
                              // returns the error of the best mode, writes the end values and the color index
                              // of each point (all the same)
//not 100%: in the inner loop of the table setup LS3DF reloads a_exp, i, 8 - bits, bits (we: bits, a_exp,
// 8 - bits, i) and does the >> of b_exp first (we: the <<); 5 instructions. Same logic. The same variables
// are used in both parts (ch, i, w), and 'valid' is a char: that gives LS3DF's stack slots
// LS3DF 0x10084250
static double allSame(int *num_colors, int num_points, double (*points)[3], double scale[], int ends[][3],
   int indices[]){

                              //bits of R, G, B in a 565 color
   static int size[3] = {5, 6, 5};
                              //colors between two end values: (w_a*a + w_b*b + bias) / div
   static int intCoeff[3][4] = {
   {1, 0, 0, 1},              //a
   {1, 1, 0, 2},              //(a + b) / 2
   {1, 2, 1, 3},              //(a + 2b + 1) / 3
   };
                              //[value][channel][mode]
   static struct S_single_match grid[256][3][3];
   static int initFlag;
                              //error of each interpolation mode
   static double colorError[3];

   int c, ch, bits, max, a_exp, b_exp, v, w, i, k, n, dir;
   char valid;
   int cand[2];
   int choice[3][3];          //[channel][mode]
   struct S_single_match *e;
   double d;

   if(!initFlag){
      initFlag = 1;
                              //ch, i: the two end values; w: interpolation mode
      for(c = 0; c < 3; c++){
         bits = size[c];
         max = (1 << bits) - 1;
         for(ch = max; ch >= 0; ch--){
            for(i = (1 << bits) - 1; i >= 0; i--){
               a_exp = (ch >> (2*bits - 8)) | (ch << (8 - bits));
               b_exp = (i >> (2*bits - 8)) | (i << (8 - bits));
               for(w = 0; w < 3; w++){
                  v = (intCoeff[w][0]*a_exp + intCoeff[w][1]*b_exp + intCoeff[w][2]) /
                     intCoeff[w][3];
                  e = &grid[v][c][w];
                  if(!e->valid || abs(e->end[0] - e->end[1]) > abs(b_exp - a_exp)){
                     e->valid = 1;
                     e->end[0] = ch << (8 - bits);
                     e->end[1] = i << (8 - bits);
                  }
               }
            }
         }
      }
   }
                              //i: interpolation mode
   for(i = 0; i < *num_colors - 1; i++){
      static double error[2]; //error of the 2 candidates

      colorError[i] = 0.0;
      for(ch = 0; ch < 3; ch++){
         v = (int)floor(points[0][ch]*255.0/scale[ch] + 0.5);
         if(v < 0)
            v = 0;
         else
         if(v >= 256)
            v = 255;
                              //the nearest valid value in each direction
         dir = 1;
         valid = grid[v][ch][i].valid;
         for(k = 0; k < 2; k++, dir = -dir){
            w = v;
            if(!valid || (points[0][ch]*255.0/scale[ch] - v)*dir > 0.0){
               w = v + dir;
               if(w < 0)
                  w = 0;
               else
               if(w >= 256)
                  w = 255;
               while(!grid[w][ch][i].valid)
                  w += dir;
            }
            error[k] = 0.0;
            for(n = 0; n < num_points; n++){
               d = w*scale[ch] - points[n][ch]*255.0;
               error[k] += d*d;
            }
            cand[k] = w;
         }
         if(error[0] < error[1]){
            colorError[i] += error[0];
            choice[ch][i] = cand[0];
         }else
         if(error[0] > error[1]){
            colorError[i] += error[1];
            choice[ch][i] = cand[1];
         }else{
            colorError[i] += error[1];
            choice[ch][i] = (v & 1) ? cand[0] : cand[1];
         }
      }
   }
                              //best mode (with 2 colors, i stays at the end value of the loop)
   if(*num_colors == 4){
      if(colorError[0] <= colorError[1])
         i = (colorError[0] <= colorError[2]) ? 0 : 2;
      else
         i = (colorError[1] <= colorError[2]) ? 1 : 2;
   }else
   if(*num_colors == 3){
      i = 0;
      if(colorError[0] > colorError[1])
         i = 1;
   }
   for(ch = 0; ch < 3; ch++)
      for(k = 0; k < 2; k++)
         ends[k][ch] = grid[choice[ch][i]][ch][i].end[k] >> (8 - size[ch]);
   for(n = 0; n < num_points; n++)
      indices[n] = i + 1;
   if(i)
      *num_colors = i + 2;
   return colorError[i];
}

//----------------------------
                              //roundMult of ends_in and of the end pairs blended from them; keeps the best;
                              // *num_colors: 3 or 4 in, the colors used out
// LS3DF 0x100847a0
static double mapAndRoundMult(int *num_colors, int num_modes, int num_points, double (*points)[3], double *weights,
   double scale[], double ends_in[][3], int ends[][3], int indices[]){

                              //number of blended end pairs and their weights, per (mode, colors - 2);
                              // end e = w[0]*ends[0] + w[1]*ends[1]
   static int mapNumber[2][3] = {{2, 0, 0}, {6, 2, 0}};
   static double mapCoeff[4][6][2][2] = {
   {{{2.0, -1.0}, {0.0, 1.0}}, {{1.0, 0.0}, {-1.0, 2.0}}},
   {0},
   {{{1.0, 0.0}, {0.0, 1.0}}, {{1.0, 0.0}, {-2.0, 3.0}}, {{3.0, -2.0}, {0.0, 1.0}}, {{2.0, -1.0}, {-1.0, 2.0}},
      {{1.5, -0.5}, {0.0, 1.0}}, {{1.0, 0.0}, {-0.5, 1.5}}},
   {{{1.5, -0.5}, {0.0, 1.0}}, {{1.0, 0.0}, {-0.5, 1.5}}},
   };
                              //the blended end pair
   static double colorInVar[2][3];
   static double e[2];        //error of each try

   int mode[2];
   int try_ends[2][2][3];
   int try_indices[2][MAX_BLOCK_POINTS];
   int m, j, k, c, cur, n;

   mode[0] = (*num_colors == 4);
   e[0] = roundMult(mode[0] + 3, num_points, points, weights, scale, ends_in, try_ends[0], try_indices[0]);
                              //cur: the slot for the next try (the worse one)
   cur = 1;
   num_modes -= 2;
   *num_colors -= 2;
   for(m = 0; m < num_modes; m++){
      for(j = 0; j < mapNumber[m][*num_colors]; j++){
         for(k = 0; k < 2; k++)
            for(c = 0; c < 3; c++)
               colorInVar[k][c] = mapCoeff[m*2 + *num_colors][j][k][0]*ends_in[0][c] +
                  mapCoeff[m*2 + *num_colors][j][k][1]*ends_in[1][c];
         mode[cur] = m;
         e[cur] = roundMult(m + 3, num_points, points, weights, scale, colorInVar, try_ends[cur],
            try_indices[cur]);
         if(e[cur] < e[1 - cur])
            cur = 1 - cur;
      }
   }
   cur = 1 - cur;
   for(n = 0; n < num_points; n++)
      indices[n] = try_indices[cur][n];
   memcpy(ends, try_ends[cur], sizeof(try_ends[cur]));
   *num_colors = mode[cur] + 3;
   return e[cur];
}

//----------------------------
                              //better 565 end colors near ends_in: for each channel 2 roundings of each end
                              // value (4 combinations), all 64 combinations of the 3 channels are tried with
                              // num_colors colors; writes the end values and the color index of each point,
                              // returns the error
// LS3DF 0x10084980
static double roundMult(int num_colors, int num_points, double (*points)[3], double *weights, double scale[],
   double ends_in[][3], int ends[][3], int indices[]){

   static const int bitNum[3] = {5, 6, 5};
   static double cf;
                              //[channel][end combination][color], 0..scale
   static double ramp[3][4][4];
                              //[channel][end combination][point*colors + color]
   static double rampVal[3][4][64];
   static double m;           //smallest error

   int comb[3][4][4];         //[channel][end combination][end values, then the colors between]
   int c, k, r, j, n, i, q, step, mask, best, idx;
   double *e0, *e1, *e2, *p, *c0, *c1, *c2;
   double err, min, e, a, b, m01;

   for(c = 0; c < 3; c++){
      step = 1 << (8 - bitNum[c]);
      mask = 0x100 - step;
      for(k = 0; k < 2; k++){
         if(scale[c] != 0.0)
            cf = (ends_in[k][c] / scale[c] * 255.0);
         else
            cf = 0.0;
         q = (int)floor(cf);
         if(q < 0)
            q = 0;
         else
         if(q >= 256)
            q = mask;
         q &= mask;
         if(!((q >> bitNum[c]) + q <= cf) && q - step >= 0)
            q -= step;
         comb[c][0][k] = comb[c][1 + k][k] = (q >> bitNum[c]) + q;
         if(q + step < 256)
            q += step;
         comb[c][2 - k][k] = comb[c][3][k] = (q >> bitNum[c]) + q;
      }
   }
                              //colors of each end combination and their error for each point
   if(num_colors == 3){
      for(c = 0; c < 3; c++){
         for(r = 0; r < 4; r++){
            comb[c][r][2] = (comb[c][r][0] + comb[c][r][1]) / 2;
            for(j = 0; j < 3; j++)
               ramp[c][r][j] = comb[c][r][j] * scale[c] * (1.0/255.0);
            p = rampVal[c][r];
            for(n = 0; n < num_points; n++){
               *p++ = (points[n][c] - ramp[c][r][0]) * (points[n][c] - ramp[c][r][0]) * weights[n];
                              //the brackets give LS3DF's factor order (VC6's symbol numbering)
               *p++ = (points[n][c] - ramp[c][r][1]) * ((points[n][c] - ramp[c][r][1]) * weights[n]);
               *p++ = (points[n][c] - ramp[c][r][2]) * (points[n][c] - ramp[c][r][2]) * weights[n];
            }
         }
      }
   }else
   if(num_colors == 4){
      for(c = 0; c < 3; c++){
         for(r = 0; r < 4; r++){
            comb[c][r][2] = (comb[c][r][0]*2 + comb[c][r][1] + 1) / 3;
            comb[c][r][3] = (comb[c][r][1]*2 + comb[c][r][0] + 1) / 3;
            for(j = 0; j < 4; j++)
               ramp[c][r][j] = comb[c][r][j] * scale[c] * (1.0/255.0);
            p = rampVal[c][r];
            for(n = 0; n < num_points; n++){
               *p++ = (points[n][c] - ramp[c][r][0]) * (points[n][c] - ramp[c][r][0]) * weights[n];
               *p++ = (points[n][c] - ramp[c][r][1]) * (points[n][c] - ramp[c][r][1]) * weights[n];
               *p++ = (points[n][c] - ramp[c][r][2]) * (points[n][c] - ramp[c][r][2]) * weights[n];
               *p++ = (points[n][c] - ramp[c][r][3]) * (points[n][c] - ramp[c][r][3]) * weights[n];
            }
         }
      }
   }
                              //the best of the 64 combinations of the 3 channels
   if(num_colors == 4){
      best = -1;
      m = (scale[2]*scale[2] + scale[1]*scale[1] + scale[0]*scale[0]) * 32.0;
      for(i = 0; i < 64; i++){
         e0 = rampVal[0][i & 3];
         e1 = rampVal[1][(i >> 2) & 3];
         e2 = rampVal[2][i >> 4];
         err = 0.0;
                              //fall through: the points from num_points - 1 down to 0
         switch(num_points){
         case 16:  err += Point4Err(e0, e1, e2, 60);
         case 15:  err += Point4Err(e0, e1, e2, 56);
         case 14:  err += Point4Err(e0, e1, e2, 52);
         case 13:  err += Point4Err(e0, e1, e2, 48);
         case 12:  err += Point4Err(e0, e1, e2, 44);
         case 11:  err += Point4Err(e0, e1, e2, 40);
         case 10:  err += Point4Err(e0, e1, e2, 36);
         case 9:  err += Point4Err(e0, e1, e2, 32);
         case 8:  err += Point4Err(e0, e1, e2, 28);
         case 7:  err += Point4Err(e0, e1, e2, 24);
         case 6:  err += Point4Err(e0, e1, e2, 20);
         case 5:  err += Point4Err(e0, e1, e2, 16);
         case 4:  err += Point4Err(e0, e1, e2, 12);
         case 3:  err += Point4Err(e0, e1, e2, 8);
         case 2:  err += Point4Err(e0, e1, e2, 4);
         case 1:  err += Point4Err(e0, e1, e2, 0);
         }
         if(err < m){
            m = err;
            best = i;
         }
      }
   }else
   if(num_colors == 3){
      best = -1;
      m = (scale[2]*scale[2] + scale[1]*scale[1] + scale[0]*scale[0]) * 32.0;
      for(i = 0; i < 64; i++){
         e0 = rampVal[0][i & 3];
         e1 = rampVal[1][(i >> 2) & 3];
         e2 = rampVal[2][i >> 4];
         err = 0.0;
                              //fall through: the points from num_points - 1 down to 0
         switch(num_points){
         case 16:  POINT3_ERR(45);
         case 15:  POINT3_ERR(42);
         case 14:  POINT3_ERR(39);
         case 13:  POINT3_ERR(36);
         case 12:  POINT3_ERR(33);
         case 11:  POINT3_ERR(30);
         case 10:  POINT3_ERR(27);
         case 9:  POINT3_ERR(24);
         case 8:  POINT3_ERR(21);
         case 7:  POINT3_ERR(18);
         case 6:  POINT3_ERR(15);
         case 5:  POINT3_ERR(12);
         case 4:  POINT3_ERR(9);
         case 3:  POINT3_ERR(6);
         case 2:  POINT3_ERR(3);
         case 1:  POINT3_ERR(0);
         }
         if(err < m){
            m = err;
            best = i;
         }
      }
   }
   c0 = ramp[0][best & 3];
   c1 = ramp[1][(best >> 2) & 3];
   c2 = ramp[2][best >> 4];
   for(c = 0; c < 3; c++)
      for(k = 0; k < 2; k++)
         ends[k][c] = comb[c][(best >> (c << 1)) & 3][k] >> (8 - bitNum[c]);
   err = 0.0;
   for(n = 0; n < num_points; n++){
      idx = -1;
      min = scale[2]*scale[2] + scale[1]*scale[1] + scale[0]*scale[0];
      min += min;
      for(j = 0; j < num_colors; j++){
         e = ((points[n][0] - c0[j])*(points[n][0] - c0[j]) + (points[n][1] - c1[j])*(points[n][1] - c1[j]) +
            (points[n][2] - c2[j])*(points[n][2] - c2[j])) * weights[n];
         if(e < min){
            min = e;
            idx = j;
         }
      }
      indices[n] = idx;
      err += min;
   }
   return err;
}

//----------------------------
                              //5 modes: 8 levels; 6 levels; 6 levels without the zeros (index 6), without the
                              // ones (index 7), without both; the valid mode with the smallest error
//not 100%: register choice and the order of the array initializations differ. Same logic
// LS3DF 0x10085c50
void CodeAlphaBlock(struct S_alpha_block *block){

                              //the values of each mode
   static double alphaFiltered[5][16];
   static double e[5];        //error of each mode

   int mode_colors[5] = {8, 6, 6, 6, 6};
   int zero_code[5] = {0, 0, 1, 0, 1};
   int one_code[5] = {0, 0, 0, 1, 1};
   int count[5] = {0, 0, 0, 0, 0};
   int has_zero, has_one;
   int try_mode[5];
   int mode_ends[5][2];
   int mode_indices[5][16];
   int i, m, best, k;

   for(i = 0; i < block->num_points; i++){
      alphaFiltered[0][count[0]++] = block->values[i];
      alphaFiltered[1][count[1]++] = block->values[i];
      if(block->values[i] != 0.0)
         alphaFiltered[2][count[2]++] = block->values[i];
      if(block->values[i] != 1.0)
         alphaFiltered[3][count[3]++] = block->values[i];
      if(block->values[i] != 0.0 && block->values[i] != 1.0)
         alphaFiltered[4][count[4]++] = block->values[i];
   }
   has_zero = (block->zero_special && count[0] != count[2]);
   has_one = (block->one_special && count[0] != count[3]);
   try_mode[0] = 1;
   try_mode[1] = 1;
   try_mode[2] = (count[2] != count[1]);
   try_mode[3] = (count[3] != count[1]);
   try_mode[4] = (count[1] != count[4]);
   for(m = 0; m < 5; m++){
      if(try_mode[m]){
         e[m] = quantizeAlpha(mode_colors[m], count[m], alphaFiltered[m], mode_ends[m], mode_indices[m]);
         try_mode[m] = 1;
         if(has_zero && !zero_code[m])
            try_mode[m] &= (mode_ends[m][0] == 0 || mode_ends[m][1] == 0);
         if(has_one && !one_code[m])
            try_mode[m] &= (mode_ends[m][0] == 1 || mode_ends[m][1] == 1);
      }
   }
   for(m = 0; m < 5; m++)
      if(try_mode[m])
         break;
   best = m;
   for(m++; m < 5; m++)
      if(try_mode[m] && e[m] < e[best])
         best = m;
   block->mode = mode_colors[best];
   block->ends[1] = mode_ends[best][1];
   block->ends[0] = mode_ends[best][0];
   k = 0;
   for(i = 0; i < block->num_points; i++){
      if(block->values[i] == 0.0 && zero_code[best])
         block->indices[i] = 6;
      else
      if(block->values[i] == 1.0 && one_code[best])
         block->indices[i] = 7;
      else
         block->indices[i] = mode_indices[best][k++];
   }
}

//----------------------------
                              //level indices and 8-bit end values for 1-D values (alpha) with num_colors levels;
                              // returns the error (in 0..255 units, squared)
//not 100%: register and stack slot choice differ; some 3-factor products are evaluated in another order,
// which can round differently in the last bit
// LS3DF 0x10085f90
static double quantizeAlpha(int num_colors, int num_points, double values[], int ends[], int indices[]){

   static double nD;          //number of values
   static double nR;          //1 / nD
   static double qS;          //mean of the values
   static double endPoint[2];
                              //the ends before the last fit (never read)
   static double endPoint_[2];
   static double alphaCentered[16];
   static double binBoundary[7];
   static double k2;          //sums of the level indices k: k*k, k, k*value
   static double kS;
   static double kq;
   static double den;
   static double num;
   static double e;

   int tries = 64;
   int i, k, j, m1, stable, used, dir, old, pt;
   int counts[8];             //points per level; at the end: the 8-bit levels
   int ext[2][8];
   double step, a, b, emax, aa, ab, bb, det, emax2, scale, one_m, p0, p1, q, r, lo0, hi0, lo1, hi1, z, g;
   double gab, h, f, fh, d, sxx1, s, msx, t2, sxy2, sxx2, num2;

   if(!num_points)
      return 0.0;
   nD = num_points;
   nR = 1.0 / nD;
   qS = endPoint[0] = endPoint[1] = values[0];
   *indices = 0;
   for(i = 1; i < num_points; i++){
      if(endPoint[0] > values[i])
         endPoint[0] = values[i];
      if(endPoint[1] < values[i])
         endPoint[1] = values[i];
      qS += values[i];
      *indices = 0;
   }
   qS *= nR;
   for(i = 0; i < num_points; i++)
      alphaCentered[i] = values[i] - qS;
   m1 = num_colors - 1;
   endPoint[0] = endPoint[0] - qS;
   endPoint[1] -= qS;
again:
   stable = 1;
   if(m1 > 0){
      step = (endPoint[1] - endPoint[0]) / m1;
      for(k = 0; m1 > k; k++){
         counts[k] = 0;
         binBoundary[k] = (k + 0.5)*step + endPoint[0];
      }
   }
   counts[m1] = 0;
   for(i = 0; i < num_points; i++){
      for(k = 0; k < m1; k++)
         if(alphaCentered[i] < binBoundary[k])
            break;
      old = indices[i];
      indices[i] = k;
      counts[k]++;
      stable &= (old == k);
   }
   used = 0;
   for(k = 0; k < num_colors; k++)
      used += (counts[k] != 0);
   if(used == 1)
      goto done;
                              //least squares fit of the values to the level indices, the ends clamped to
                              // 0..1 (as searchClipped43Mult)
   kq = kS = k2 = 0.0;
   for(i = 0; i < num_points; i++){
      kq += indices[i]*alphaCentered[i];
      kS += indices[i];
      k2 += (double)indices[i]*indices[i];
   }
   kS = kS * nR;
   k2 = k2 - (kS*kS*nD);
   a = -kS;
   emax = num_colors - 1.0;
   b = emax - kS;
   aa = nD*a*a + k2;
   ab = nD*b*a + k2;
   emax2 = emax*emax;
   bb = nD*b*b + k2;
   det = aa*bb;
   scale = emax2*k2*det*det;
   p0 = -(k2*qS);
   one_m = 1.0 - qS;
   q = kq*a;
   r = kq*b;
   p1 = one_m*k2;
   lo1 = (p0 - r)*aa;
   hi0 = p1 - q;
   lo0 = p0 - q;
   hi1 = (p1 - r)*aa;
   z = CLAMP0(lo0, hi0)*ab;
   lo0 *= det;
   endPoint_[0] = endPoint[0];
   hi0 = hi0 * det;
   endPoint_[1] = endPoint[1];
   g = CLAMP(z, lo1, hi1);
   gab = g*ab;
   h = g*bb;
   f = CLAMP(gab, lo0, hi0);
   fh = f - h;
   d = h*a - b*f;
   num = k2*fh*fh + d*nD*d - kq*kq*scale;
   den = k2*scale;
   endPoint[0] = (f/det + q)/k2;
   endPoint[1] = (h/det + r)/k2;
   if(!tries--)
      goto done;
   if(!stable)
      goto again;
                              //stable: try to move the lowest/highest point of a level to the next level
   for(k = 0; k < num_colors; k++)
      ext[0][k] = -1;
   for(i = 0; i < num_points; i++){
      k = indices[i];
      if(ext[0][k] == -1)
         ext[0][k] = ext[1][k] = i;
      else{
         if(alphaCentered[ext[0][k]] > alphaCentered[i])
            ext[0][k] = i;
         if(alphaCentered[ext[1][k]] < alphaCentered[i])
            ext[1][k] = i;
      }
   }
   sxx1 = k2 + 1.0;
   for(dir = 0; dir < 2; dir++){
      s = 1.0;
      if(dir)
         s = -1.0;
      msx = nR*s + kS;
      t2 = sxx1 - 2.0*kS*s - nR;
      for(j = dir; j < dir + m1; j++){
         if(!counts[j])
            continue;
         if(counts[j] <= 1 && used <= 2)
            continue;
         pt = ext[1 - dir][j];
         sxy2 = s*alphaCentered[pt] + kq;
         a = -msx;
         sxx2 = 2.0*j*s + t2;
         b = emax - msx;
         aa = a*a*nD + sxx2;
         bb = b*b*nD + sxx2;
         ab = b*a*nD + sxx2;
         det = bb*aa;
         scale = emax2*det*det*sxx2;
         p1 = sxx2*one_m;
         p0 = -(qS*sxx2);
         q = sxy2*a;
         r = b*sxy2;
         lo0 = p0 - q;
         hi0 = p1 - q;
         lo1 = (p0 - r)*aa;
         hi1 = (p1 - r)*aa;
         z = CLAMP0(lo0, hi0)*ab;
         lo0 *= det;
         hi0 *= det;
         g = CLAMP(z, lo1, hi1);
         h = bb*g;
         gab = g*ab;
         f = CLAMP(gab, lo0, hi0);
         d = h*a - f*b;
         fh = f - h;
         num2 = d*d*nD + fh*fh*sxx2 - scale*sxy2*sxy2;
         scale *= sxx2;
         if(num2*den < scale*num){
            num = num2;
            endPoint[0] = (f/det + a*sxy2)/sxx2;
            den = scale;
            endPoint[1] = (h/det + b*sxy2)/sxx2;
            goto again;
         }
      }
   }
done:
   for(k = 0; k < 2; k++){
      counts[k] = (int)floor((qS + endPoint[k])*255.0 + 0.5);
      if(counts[k] < 0)
         counts[k] = 0;
      else
      if(counts[k] > 255)
         counts[k] = 255;
   }
   for(k = 2; k < num_colors; k++)
      counts[k] = ((num_colors - k)*counts[0] + (k - 1)*counts[1] + (num_colors - 2)/2) / m1;
   ends[0] = counts[0];
   ends[1] = counts[1];
   e = 0.0;
   for(i = 0; i < num_points; i++){
      j = 0;
      for(k = 1; k < num_colors; k++)
         if(fabs(counts[k] - values[i]*255.0) < fabs(counts[j] - values[i]*255.0))
            j = k;
      indices[i] = j;
      d = counts[j] - values[i]*255.0;
      e += d*d;
   }
   return e;
}

//----------------------------
