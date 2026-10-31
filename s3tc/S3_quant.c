// S3TC block quantizer (s3tc.lib, S3 Inc.; compiled into LS3DF.dll). The file name follows LS3D's
// S3_quant.obj. The library is C, built with VC6 SP3 (/O2), not with the engine's compiler. Only CodeRGBBlock and CodeAlphaBlock have known names (LS3D publics); the names of the static
// functions and variables are guesses.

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
                              // for the channel combination e0, e1, e2 of RefineEnds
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

                              //scratch values of the quantizer
static double max_dist;
static double dist;
static double projections[MAX_BLOCK_POINTS];
static double cov[3][3];      //covariance of the block colors (upper triangle), then its powers
static double cov_sq[3][3];   //cov squared (upper triangle)
static double cov_trace;
static double axis_scale;
static double sorted_points[MAX_BLOCK_POINTS][3];
static double sorted_weights[MAX_BLOCK_POINTS];
                              //running sums of the clusters for the 3 split levels of BestSplit
static double split_sum[3][3];
static double split_err[3];
static double split_weight[3];
                              //best ratio found by BestSplit; never reset, so it carries over from the
                              // previous calls (as in LS3DF)
static double best_num;
static double best_den = 1.0;
                              //the same for BestSplitClamped
static double sorted_points2[MAX_BLOCK_POINTS][3];
static double sorted_weights2[MAX_BLOCK_POINTS];
static double split2_sum[3][3];
static double split2_err[3];
static double split2_weight[3];
static double best2_num;
static double best2_den = 1.0;

static int channel_bits[3] = {5, 6, 5};   //bits of R, G, B in a 565 color
                              //colors between two end values: (w_a*a + w_b*b + bias) / div
static int interp_modes[3][4] = {
   {1, 0, 0, 1},              //a
   {1, 1, 0, 2},              //(a + b) / 2
   {1, 2, 1, 3},              //(a + 2b + 1) / 3
};
                              //FitEnds: number of blended end pairs and their weights, per (mode, colors - 2);
                              // end e = w[0]*ends[0] + w[1]*ends[1]
static int blend_count[2][3] = {{2, 0, 0}, {6, 2, 0}};
static double blend_weights[4][6][2][2] = {
   {{{2.0, -1.0}, {0.0, 1.0}}, {{1.0, 0.0}, {-1.0, 2.0}}},
   {0},
   {{{1.0, 0.0}, {0.0, 1.0}}, {{1.0, 0.0}, {-2.0, 3.0}}, {{3.0, -2.0}, {0.0, 1.0}}, {{2.0, -1.0}, {-1.0, 2.0}},
      {{1.5, -0.5}, {0.0, 1.0}}, {{1.0, 0.0}, {-0.5, 1.5}}},
   {{{1.5, -0.5}, {0.0, 1.0}}, {{1.0, 0.0}, {-0.5, 1.5}}},
};
static double ends_try[2][3];
static double try_err[2];
static double mode_err[3];
static double cand_err[2];
                              //end values (shifted to 8 bits) that give an 8-bit value with an interpolation
                              // mode; the pair with the smallest difference
struct S_single_match{
   char valid;
   unsigned char end[2];
};
static struct S_single_match single_match[256][3][3];   //[value][channel][mode]
static int single_match_ready;
                              //RefineEnds
static const int refine_bits[3] = {5, 6, 5};
static double refine_x;
static double comb_colors[3][4][4];   //[channel][end combination][color], 0..scale
static double comb_err[3][4][64];     //[channel][end combination][point*colors + color]
static double refine_min;

                              //CodeRGBBlock
static double inv_num_points;
static double rgb_scale[3];
static double rgb_points[MAX_BLOCK_POINTS][3];
static double rgb_mean[3];
static double rgb_centered[MAX_BLOCK_POINTS][3];
static double rgb_range[2][3];
static double unique_points[MAX_BLOCK_POINTS][3];
static double unique_centered[MAX_BLOCK_POINTS][3];
static double unique_weights[MAX_BLOCK_POINTS];
static double rgb_axis[3];
static double split_errs[2];
static double split_ends[2][2][3];

                              //CodeAlphaBlock
static double alpha_values[5][16];
static double alpha_mode_err[5];
                              //AlphaFit
static double alpha_n;
static double alpha_inv_n;
static double alpha_mean;
static double alpha_ends[2];
static double alpha_centered[16];
static double alpha_thresholds[8];
static double alpha_sxx;
static double alpha_sx;
static double alpha_sxy;
static double alpha_den;
static double alpha_num;
static double alpha_err;
                              //the ends before the last fit (never read)
static double alpha_old_ends[2];

//----------------------------

static void PrincipalAxis(int num_points, double (*points)[3], double *axis);
static void FarthestPairAxis(int num_points, double (*points)[3], double *axis);
static void SortAlongAxis(int num_points, double (*points)[3], double *axis, int *order, int last_of_equal);
static int SameOrReversed(int count, int *a, int *b);
static double BestSplit(int *num_colors, int num_points, double (*points)[3], double *weights, int *order,
   double (*ends)[3], double *sum);
static double BestSplitClamped(int *num_colors, int num_points, double (*points)[3], double *weights, int *order,
   double (*range)[3], double (*ends)[3], double *sum);
static double SingleColorFit(int *num_colors, int num_points, double (*points)[3], double *scale, int (*ends)[3],
   int *indices);
static double FitEnds(int *num_colors, int num_modes, int num_points, double (*points)[3], double *weights,
   double *scale, double (*ends_in)[3], int (*ends)[3], int *indices);
static double RefineEnds(int num_colors, int num_points, double (*points)[3], double *weights, double *scale,
   double (*ends_in)[3], int (*ends)[3], int *indices);
static double AlphaFit(int num_colors, int num_points, double *values, int *ends, int *indices);

//----------------------------
                              //unique colors, the 2 sort/split passes (ring of the last 16 sort orders: stop
                              // when an order repeats), a clamped pass if the ends are out of range, FitEnds
// LS3DF 0x100820e0
void CodeRGBBlock(struct S_rgb_block *block){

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
   inv_num_points = 1.0 / num_d;
   for(c = 0; c < 3; c++)
      rgb_scale[c] = (block->weights[c] < 0.0) ? 0.0 : block->weights[c];
   for(c = 0; c < 3; c++){
      rgb_mean[c] = 0.0;
      for(i = 0; i < n; i++){
         all_same &= (fabs(block->points[i][c] - block->points[0][c]) < 1.0/2048.0);
         rgb_points[i][c] = block->points[i][c] * rgb_scale[c];
         rgb_mean[c] += rgb_points[i][c];
      }
   }
   if(all_same){
      nc[0] = block->num_colors;
      SingleColorFit(&nc[0], n, rgb_points, rgb_scale, block->ends, block->indices);
      block->out_colors = nc[0];
      return;
   }
   for(c = 0; c < 3; c++){
      rgb_mean[c] /= num_d;
      for(i = 0; i < n; i++)
         rgb_centered[i][c] = rgb_points[i][c] - rgb_mean[c];
      rgb_range[0][c] = -rgb_mean[c];
      rgb_range[1][c] = rgb_scale[c] - rgb_mean[c];
   }
   num_unique = 0;
   for(i = 0; i < n; i++){
      for(j = 0; j < num_unique; j++)
         if(unique_points[j][0] == rgb_points[i][0] && unique_points[j][1] == rgb_points[i][1] &&
            unique_points[j][2] == rgb_points[i][2])
            break;
      if(j == num_unique){
         unique_points[j][0] = rgb_points[i][0];
         unique_points[j][1] = rgb_points[i][1];
         unique_points[j][2] = rgb_points[i][2];
         unique_weights[j] = 1.0;
         num_unique++;
         unique_centered[j][0] = rgb_centered[i][0];
         unique_centered[j][1] = rgb_centered[i][1];
         unique_centered[j][2] = rgb_centered[i][2];
      }else{
         unique_centered[j][0] += rgb_centered[i][0];
         unique_centered[j][1] += rgb_centered[i][1];
         unique_centered[j][2] += rgb_centered[i][2];
         unique_weights[j] += 1.0;
      }
      point_unique[i] = j;
   }
   for(j = 0; j < num_unique; j++){
      unique_weights[j] = inv_num_points * unique_weights[j];
      unique_centered[j][0] = inv_num_points * unique_centered[j][0];
      unique_centered[j][1] = inv_num_points * unique_centered[j][1];
      unique_centered[j][2] = inv_num_points * unique_centered[j][2];
   }
   if(num_unique == 2){
      block->out_colors = num_unique;
      FitEnds(&block->out_colors, block->num_colors, num_unique, unique_points, unique_weights, rgb_scale,
         unique_points, block->ends, fit_indices);
      for(i = 0; i < n; i++)
         block->indices[i] = fit_indices[point_unique[i]];
      return;
   }
   k = 0;
   wrapped = 0;
   PrincipalAxis(n, rgb_centered, rgb_axis);
   SortAlongAxis(num_unique, unique_points, rgb_axis, orders[k], 0);
   for(s = 0; s < 2; s++){
      tries = 16;
      do{
         nc[s] = block->num_colors - 1;
                              //the first try of the second pass starts from the farthest pair
         if(s + tries - 1 != 16){
            split_errs[s] = BestSplit(&nc[s], num_unique, unique_centered, unique_weights, orders[k], split_ends[s],
               rgb_axis);
            best = s;
         }else
            FarthestPairAxis(num_unique, unique_points, rgb_axis);
         k = (k + 1) % 16;
         wrapped |= (k == 0);
         for(stable = 0; stable < 2; stable++){
            SortAlongAxis(num_unique, unique_points, rgb_axis, orders[k], stable);
            for(j = k - 1; j >= 0; j--)
               if((found = SameOrReversed(num_unique, orders[j], orders[k])) != 0)
                  break;
            if(!found && wrapped)
               for(j = k + 1; j < 16; j++)
                  if((found = SameOrReversed(num_unique, orders[j], orders[k])) != 0)
                     break;
            if(!found || !tries)
               break;
         }
      }while(tries-- && !found);
      for(i = 0; i < num_unique; i++)
         split_order[s][i] = orders[k][i];
   }
   if(best == 1)
      best = (split_errs[0] < split_errs[1]) ? 0 : 1;
   outside = 0;
   for(s = 0; s < 2; s++)
      for(c = 0; c < 3; c++)
         outside = (outside || split_ends[best][s][c] < rgb_range[0][c] || split_ends[best][s][c] > rgb_range[1][c]);
   if(outside){
      for(i = 0; i < num_unique; i++)
         orders[0][i] = split_order[best][i];
      tries = 8;
      wrapped = 0;
      k = 0;
      do{
         nc[best] = block->num_colors - 1;
         split_errs[best] = BestSplitClamped(&nc[best], num_unique, unique_centered, unique_weights, orders[k],
            rgb_range, split_ends[best], rgb_axis);
         k = (k + 1) % 16;
         wrapped |= (k == 0);
         for(stable = 0; stable < 2; stable++){
            SortAlongAxis(num_unique, unique_points, rgb_axis, orders[k], stable);
            for(j = k - 1; j >= 0; j--)
               if((found = SameOrReversed(num_unique, orders[j], orders[k])) != 0)
                  break;
            if(!found && wrapped)
               for(j = k + 1; j < 16; j++)
                  if((found = SameOrReversed(num_unique, orders[j], orders[k])) != 0)
                     break;
            if(!found)
               break;
         }
      }while(tries-- && !found);
   }
   for(i = 0; i < 2; i++)
      for(c = 0; c < 3; c++)
         split_ends[1 - best][i][c] = split_ends[best][i][c] + rgb_mean[c];
   block->out_colors = nc[best] + 1;
   FitEnds(&block->out_colors, block->num_colors, num_unique, unique_points, unique_weights, rgb_scale,
      split_ends[1 - best], block->ends, fit_indices);
   for(i = 0; i < n; i++)
      block->indices[i] = fit_indices[point_unique[i]];
}

//----------------------------
                              //main axis of the points: eigenvector of the largest eigenvalue of their
                              // covariance, found by squaring the matrix (power iteration)
//not 100%: one dec eax at another place. The parentheses in the cov[0][2] line load the operands of
// x*z and y*z in LS3DF's order; without them (or with +=) the other operand comes first
// LS3DF 0x10082a20
static void PrincipalAxis(int num_points, double (*points)[3], double *axis){

   int i, j, k, iter, step;
   double scale;

   cov[0][0] = cov[0][1] = cov[0][2] = cov[1][1] = cov[1][2] = cov[2][2] = 0.0;
   for(i = 0; i < num_points; i++){
      cov[0][0] += points[i][0]*points[i][0];
      cov[0][1] += points[i][1]*points[i][0];
      cov[0][2] = cov[0][2] + (points[i][0]*points[i][2]);
      cov[1][1] += points[i][1]*points[i][1];
      cov[1][2] += points[i][1]*points[i][2];
      cov[2][2] += points[i][2]*points[i][2];
   }
   for(iter = 0; iter < 3; iter++){
                              //keep the values in range
      cov_trace = cov[0][0] + cov[1][1] + cov[2][2];
      scale = 3.5 / cov_trace;
      for(i = 0; i < 3; i++)
         for(j = i; j < 3; j++)
            cov[i][j] *= scale;
                              //cov = cov^16
      for(step = 0; step < 4; step++){
         cov_sq[0][0] = cov[0][0]*cov[0][0] + cov[0][1]*cov[0][1] + cov[0][2]*cov[0][2];
         cov_sq[0][1] = (cov[0][0] + cov[1][1])*cov[0][1] + cov[0][2]*cov[1][2];
         cov_sq[0][2] = (cov[0][0] + cov[2][2])*cov[0][2] + cov[0][1]*cov[1][2];
         cov_sq[1][1] = cov[0][1]*cov[0][1] + cov[1][1]*cov[1][1] + cov[1][2]*cov[1][2];
         cov_sq[1][2] = (cov[1][1] + cov[2][2])*cov[1][2] + cov[0][1]*cov[0][2];
         cov_sq[2][2] = cov[0][2]*cov[0][2] + cov[1][2]*cov[1][2] + cov[2][2]*cov[2][2];

         cov[0][0] = cov_sq[0][0]*cov_sq[0][0] + cov_sq[0][1]*cov_sq[0][1] + cov_sq[0][2]*cov_sq[0][2];
         cov[0][1] = (cov_sq[0][0] + cov_sq[1][1])*cov_sq[0][1] + cov_sq[0][2]*cov_sq[1][2];
         cov[0][2] = (cov_sq[0][0] + cov_sq[2][2])*cov_sq[0][2] + cov_sq[0][1]*cov_sq[1][2];
         cov[1][1] = cov_sq[0][1]*cov_sq[0][1] + cov_sq[1][1]*cov_sq[1][1] + cov_sq[1][2]*cov_sq[1][2];
         cov[1][2] = (cov_sq[1][1] + cov_sq[2][2])*cov_sq[1][2] + cov_sq[0][1]*cov_sq[0][2];
         cov[2][2] = cov_sq[0][2]*cov_sq[0][2] + cov_sq[1][2]*cov_sq[1][2] + cov_sq[2][2]*cov_sq[2][2];
      }
   }
                              //row (column) of the largest diagonal element, normalized
   if(cov[0][0] > cov[1][1])
      k = (cov[0][0] > cov[2][2]) ? 0 : 2;
   else
      k = (cov[1][1] > cov[2][2]) ? 1 : 2;
   axis_scale = 1.0 / sqrt(cov[k][k]);
   for(i = 0; i < k; i++)
      axis[i] = axis_scale * cov_sq[i][k];
   for(; i < 3; i++)
      axis[i] = axis_scale * cov_sq[k][i];
}

//----------------------------
                              //unit vector from the nearer to the farther point of the two points with the
                              // largest distance
// LS3DF 0x10082e30
static void FarthestPairAxis(int num_points, double (*points)[3], double *axis){

   int i, j, best_i, best_j;
   double dx, dy, dz;

   max_dist = 0.0;
   for(i = 0; i < num_points; i++){
      for(j = i; j < num_points; j++){
         dx = points[i][0] - points[j][0];
         dy = points[i][1] - points[j][1];
         dz = points[i][2] - points[j][2];
         dist = dx*dx + dy*dy + dz*dz;
         if(dist > max_dist){
            max_dist = dist;
            best_i = i;
            best_j = j;
         }
      }
   }
   max_dist = 1.0 / sqrt(max_dist);
   axis[0] = (points[best_i][0] - points[best_j][0]) * max_dist;
   axis[1] = (points[best_i][1] - points[best_j][1]) * max_dist;
   axis[2] = (points[best_i][2] - points[best_j][2]) * max_dist;
}

//----------------------------
                              //indices of the points sorted by their projection on axis (ascending); with
                              // 'last_of_equal', the last of equal points comes first
// LS3DF 0x10082f40
static void SortAlongAxis(int num_points, double (*points)[3], double *axis, int *order, int last_of_equal){

   int is_free[MAX_BLOCK_POINTS];
   int i, k, best;

   for(i = 0; i < num_points; i++){
                              //this grouping gives LS3DF's operand order
      projections[i] = points[i][1]*axis[1] + (points[i][0]*axis[0] + points[i][2]*axis[2]);
      is_free[i] = 1;
   }
   if(last_of_equal){
      for(k = 0; k < num_points; k++){
         for(i = 0; i < num_points; i++)
            if(is_free[i])
               break;
         best = i;
         for(i++; i < num_points; i++)
            if(is_free[i] && projections[i] <= projections[best])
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
            if(is_free[i] && projections[i] < projections[best])
               best = i;
         is_free[best] = 0;
         order[k] = best;
      }
   }
}

//----------------------------
                              //1 if b is the same as a or a reversed
// LS3DF 0x100830c0
static int SameOrReversed(int count, int *a, int *b){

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
//not 100%: LS3DF keeps two loops in the num_changes == 1 case: an empty loop with 2 passes and a loop with
// 1 pass that does best[1] = best[0]. The compiler removes an empty loop; a loop with an always-false body
// stays, but then its bounds aren't constant. Same logic; the rest of the code is shifted by 26 bytes
// LS3DF 0x10083130
static double BestSplit(int *num_colors, int num_points, double (*points)[3], double *weights, int *order,
   double (*ends)[3], double *sum){

   int i, j, k, m, start, num_changes, num_used;
   int best[4];
   double val, sq_sum, a, b;

   for(i = 0; i < num_points; i++){
      for(j = 0; j < 3; j++){
         sorted_points[i][j] = points[order[i]][j];
         sorted_weights[i] = weights[order[i]];
      }
   }
   split_sum[2][0] = split_sum[2][1] = split_sum[2][2] = split_err[2] = split_weight[2] =
      split_sum[1][0] = split_sum[1][1] = split_sum[1][2] = split_err[1] = split_weight[1] =
      split_sum[0][0] = split_sum[0][1] = split_sum[0][2] = split_err[0] = split_weight[0] = 0.0;
                              //i, j, k: first point of clusters 1, 2 and 3; the sums of level 2 are those
                              // of the points from k on
   i = num_points;
   for(;;){
      j = num_points;
      for(;;){
         k = num_points;
         for(;;){
            val = -split_sum[2][0]*split_sum[2][0] - split_sum[2][1]*split_sum[2][1] -
               split_sum[2][2]*split_sum[2][2];
            if(best_num*split_err[2] >= val*best_den){
               best_num = val;
               best_den = split_err[2];
               best[0] = i;
               best[1] = j;
               best[2] = k;
            }
            if(--k < j || *num_colors < 3)
               break;
            split_sum[2][0] += sorted_points[k][0];
            split_sum[2][1] += sorted_points[k][1];
            split_sum[2][2] += sorted_points[k][2];
            split_err[2] += (5.0 - 2.0*split_weight[2] - sorted_weights[k]) * sorted_weights[k];
            split_weight[2] += sorted_weights[k];
         }
         if(--j < i)
            break;
         split_sum[2][0] = split_sum[1][0] += sorted_points[j][0];
         split_sum[2][1] = split_sum[1][1] += sorted_points[j][1];
         split_sum[2][2] = split_sum[1][2] += sorted_points[j][2];
         split_err[2] = split_err[1] += (3.0 - 2.0*split_weight[1] - sorted_weights[j]) * sorted_weights[j];
         split_weight[2] = split_weight[1] += sorted_weights[j];
      }
      if(--i < 1)
         break;
      split_sum[2][0] = split_sum[1][0] = split_sum[0][0] += sorted_points[i][0];
      split_sum[2][1] = split_sum[1][1] = split_sum[0][1] += sorted_points[i][1];
      split_sum[2][2] = split_sum[1][2] = split_sum[0][2] += sorted_points[i][2];
      split_err[2] = split_err[1] = split_err[0] +=
         (1.0 - 2.0*split_weight[0] - sorted_weights[i]) * sorted_weights[i];
      split_weight[2] = split_weight[1] = split_weight[0] += sorted_weights[i];
   }
   best[3] = num_points;
   num_changes = (best[0] != best[1]) + (best[1] != best[2]) + (best[2] != best[3]);
   if(num_changes == 1)
      best[1] = best[0];
                              //sums of the clusters weighted by the cluster index
   split_sum[2][0] = split_sum[2][1] = split_sum[2][2] = split_weight[2] = sq_sum = 0.0;
   start = 0;
   num_used = 0;
   for(m = 0; m < 4; m++){
      for(; start < best[m]; start++){
         split_weight[2] += sorted_weights[start]*m;
         sq_sum += sorted_weights[start]*m*m;
         split_sum[2][0] += m*sorted_points[start][0];
         split_sum[2][1] += m*sorted_points[start][1];
         split_sum[2][2] += m*sorted_points[start][2];
      }
      num_used += (best[m] != num_points);
   }
   split_err[2] = sq_sum - split_weight[2]*split_weight[2];
   a = -split_weight[2];
   b = num_used - split_weight[2];
   val = -split_sum[2][0]*split_sum[2][0] - split_sum[2][1]*split_sum[2][1] - split_sum[2][2]*split_sum[2][2];
   for(m = 0; m < 3; m++){
      ends[0][m] = a*split_sum[2][m] / split_err[2];
      ends[1][m] = b*split_sum[2][m] / split_err[2];
      sum[m] = split_sum[2][m];
   }
   *num_colors = (num_changes == 1) ? 1 : num_used;
   return val / split_err[2];
}

//----------------------------
                              //BestSplit with the end colors clamped to range[0]..range[1] (per channel)
//not 100%: the num_changes == 1 case as in BestSplit; the 3 compares of num_changes, the order of the
// products t*t*det*det*err and fh*fh*err, the order of the 2 terms of ends[1] and register/stack choice
// in the last part differ. Same logic, but the other product order can round differently in the last bit
// LS3DF 0x10083820
static double BestSplitClamped(int *num_colors, int num_points, double (*points)[3], double *weights, int *order,
   double (*range)[3], double (*ends)[3], double *sum){

   int i, j, k, m, start, num_changes, num_used;
   int best[4];
   double a, b, aa, ab, bb, det, scale, err_sum, sq_sum;
   double p0, p1, q, r, lo0, hi0, lo1, hi1, z, g, gab, h, f, fh, d;

   num_used = 0;
   for(i = 0; i < num_points; i++){
      for(j = 0; j < 3; j++){
         sorted_points2[i][j] = points[order[i]][j];
         sorted_weights2[i] = weights[order[i]];
      }
   }
   split2_sum[2][0] = split2_sum[2][1] = split2_sum[2][2] = split2_err[2] = split2_weight[2] =
      split2_sum[1][0] = split2_sum[1][1] = split2_sum[1][2] = split2_err[1] = split2_weight[1] =
      split2_sum[0][0] = split2_sum[0][1] = split2_sum[0][2] = split2_err[0] = split2_weight[0] = 0.0;
                              //as in BestSplit; num_used: number of the last cluster with points
   i = num_points;
   for(;;){
      j = num_points;
      for(;;){
         k = num_points;
         for(;;){
            a = -split2_weight[2];
            b = num_used - split2_weight[2];
            ab = b*a + split2_err[2];
            bb = b*b + split2_err[2];
            aa = a*a + split2_err[2];
            det = bb*aa;
            scale = (double)num_used*num_used*split2_err[2]*det*det;
            err_sum = 0.0;
            for(m = 0; m < 3; m++){
               p0 = split2_err[2]*range[0][m];
               p1 = split2_err[2]*range[1][m];
               q = a*split2_sum[2][m];
               r = b*split2_sum[2][m];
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
               err_sum += d*d + split2_err[2]*fh*fh - split2_sum[2][m]*split2_sum[2][m]*scale;
            }
            scale = split2_err[2]*scale;
            if(best2_num*scale >= err_sum*best2_den){
               best2_num = err_sum;
               best2_den = scale;
               best[0] = i;
               best[1] = j;
               best[2] = k;
            }
            if(--k < j || *num_colors < 3)
               break;
            num_used = 3;
            split2_sum[2][0] += sorted_points2[k][0];
            split2_sum[2][1] += sorted_points2[k][1];
            split2_sum[2][2] += sorted_points2[k][2];
            split2_err[2] += (5.0 - 2.0*split2_weight[2] - sorted_weights2[k]) * sorted_weights2[k];
            split2_weight[2] += sorted_weights2[k];
         }
         if(--j < i)
            break;
         num_used = 2;
         split2_sum[2][0] = split2_sum[1][0] += sorted_points2[j][0];
         split2_sum[2][1] = split2_sum[1][1] += sorted_points2[j][1];
         split2_sum[2][2] = split2_sum[1][2] += sorted_points2[j][2];
         split2_err[2] = split2_err[1] += (3.0 - 2.0*split2_weight[1] - sorted_weights2[j]) * sorted_weights2[j];
         split2_weight[2] = split2_weight[1] += sorted_weights2[j];
      }
      if(--i < 1)
         break;
      num_used = 1;
      split2_sum[2][0] = split2_sum[1][0] = split2_sum[0][0] += sorted_points2[i][0];
      split2_sum[2][1] = split2_sum[1][1] = split2_sum[0][1] += sorted_points2[i][1];
      split2_sum[2][2] = split2_sum[1][2] = split2_sum[0][2] += sorted_points2[i][2];
      split2_err[2] = split2_err[1] = split2_err[0] +=
         (1.0 - 2.0*split2_weight[0] - sorted_weights2[i]) * sorted_weights2[i];
      split2_weight[2] = split2_weight[1] = split2_weight[0] += sorted_weights2[i];
   }
   best[3] = num_points;
   num_changes = (best[1] != best[2]) + (best[2] != best[3]) + (best[0] != best[1]);
   if(num_changes == 1)
      best[1] = best[0];
   split2_sum[2][0] = split2_sum[2][1] = split2_sum[2][2] = split2_weight[2] = sq_sum = 0.0;
   start = 0;
   num_used = 0;
   for(m = 0; m < 4; m++){
      for(; start < best[m]; start++){
         split2_weight[2] = split2_weight[2] + (sorted_weights2[start]*m);
         sq_sum = sq_sum + (sorted_weights2[start]*m*m);
         split2_sum[2][0] += m*sorted_points2[start][0];
         split2_sum[2][1] += m*sorted_points2[start][1];
         split2_sum[2][2] += m*sorted_points2[start][2];
      }
      num_used += (best[m] != num_points);
   }
   split2_err[2] = sq_sum - split2_weight[2]*split2_weight[2];
   a = -split2_weight[2];
   b = num_used - split2_weight[2];
   aa = a*a + split2_err[2];
   ab = b*a + split2_err[2];
   bb = b*b + split2_err[2];
   det = bb*aa;
   scale = (double)num_used*num_used*det*det*split2_err[2];
   err_sum = 0.0;
   for(m = 0; m < 3; m++){
      p0 = split2_err[2]*range[0][m];
      p1 = split2_err[2]*range[1][m];
      q = a*split2_sum[2][m];
      r = b*split2_sum[2][m];
      lo0 = p0 - q;
      hi0 = p1 - q;
      hi1 = (p1 - r)*aa;
      lo1 = (p0 - r)*aa;
      z = CLAMP0(lo0, hi0)*ab;
      hi0 *= det;
      lo0 = lo0 * det;
      g = CLAMP(z, lo1, hi1);
      gab = g*ab;
      h = g*bb;
      f = CLAMP(gab, lo0, hi0);
      fh = f - h;
      d = h*a - f*b;
      err_sum += d*d + fh*fh*split2_err[2] - split2_sum[2][m]*split2_sum[2][m]*scale;
      ends[0][m] = (f/det + q) / split2_err[2];
      ends[1][m] = (b*split2_sum[2][m] + h/det) / split2_err[2];
      sum[m] = split2_sum[2][m];
   }
   *num_colors = (num_changes == 1) ? 1 : num_used;
   return err_sum / (scale*split2_err[2]);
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
static double SingleColorFit(int *num_colors, int num_points, double (*points)[3], double *scale, int (*ends)[3],
   int *indices){

   int c, ch, bits, max, a_exp, b_exp, v, w, i, k, n, dir;
   char valid;
   int cand[2];
   int choice[3][3];          //[channel][mode]
   struct S_single_match *e;
   double d;

   if(!single_match_ready){
      single_match_ready = 1;
                              //ch, i: the two end values; w: interpolation mode
      for(c = 0; c < 3; c++){
         bits = channel_bits[c];
         max = (1 << bits) - 1;
         for(ch = max; ch >= 0; ch--){
            for(i = (1 << bits) - 1; i >= 0; i--){
               a_exp = (ch >> (2*bits - 8)) | (ch << (8 - bits));
               b_exp = (i >> (2*bits - 8)) | (i << (8 - bits));
               for(w = 0; w < 3; w++){
                  v = (interp_modes[w][0]*a_exp + interp_modes[w][1]*b_exp + interp_modes[w][2]) /
                     interp_modes[w][3];
                  e = &single_match[v][c][w];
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
      mode_err[i] = 0.0;
      for(ch = 0; ch < 3; ch++){
         v = (int)floor(points[0][ch]*255.0/scale[ch] + 0.5);
         if(v < 0)
            v = 0;
         else
         if(v >= 256)
            v = 255;
                              //the nearest valid value in each direction
         dir = 1;
         valid = single_match[v][ch][i].valid;
         for(k = 0; k < 2; k++, dir = -dir){
            w = v;
            if(!valid || (points[0][ch]*255.0/scale[ch] - v)*dir > 0.0){
               w = v + dir;
               if(w < 0)
                  w = 0;
               else
               if(w >= 256)
                  w = 255;
               while(!single_match[w][ch][i].valid)
                  w += dir;
            }
            cand_err[k] = 0.0;
            for(n = 0; n < num_points; n++){
               d = w*scale[ch] - points[n][ch]*255.0;
               cand_err[k] += d*d;
            }
            cand[k] = w;
         }
         if(cand_err[0] < cand_err[1]){
            mode_err[i] += cand_err[0];
            choice[ch][i] = cand[0];
         }else
         if(cand_err[0] > cand_err[1]){
            mode_err[i] += cand_err[1];
            choice[ch][i] = cand[1];
         }else{
            mode_err[i] += cand_err[1];
            choice[ch][i] = (v & 1) ? cand[0] : cand[1];
         }
      }
   }
                              //best mode (with 2 colors, i stays at the end value of the loop)
   if(*num_colors == 4){
      if(mode_err[0] <= mode_err[1])
         i = (mode_err[0] <= mode_err[2]) ? 0 : 2;
      else
         i = (mode_err[1] <= mode_err[2]) ? 1 : 2;
   }else
   if(*num_colors == 3){
      i = 0;
      if(mode_err[0] > mode_err[1])
         i = 1;
   }
   for(ch = 0; ch < 3; ch++)
      for(k = 0; k < 2; k++)
         ends[k][ch] = single_match[choice[ch][i]][ch][i].end[k] >> (8 - channel_bits[ch]);
   for(n = 0; n < num_points; n++)
      indices[n] = i + 1;
   if(i)
      *num_colors = i + 2;
   return mode_err[i];
}

//----------------------------
                              //RefineEnds of ends_in and of the end pairs blended from them; keeps the best;
                              // *num_colors: 3 or 4 in, the colors used out
// LS3DF 0x100847a0
static double FitEnds(int *num_colors, int num_modes, int num_points, double (*points)[3], double *weights,
   double *scale, double (*ends_in)[3], int (*ends)[3], int *indices){

   int mode[2];
   int try_ends[2][2][3];
   int try_indices[2][MAX_BLOCK_POINTS];
   int m, j, e, c, cur, n;

   mode[0] = (*num_colors == 4);
   try_err[0] = RefineEnds(mode[0] + 3, num_points, points, weights, scale, ends_in, try_ends[0], try_indices[0]);
                              //cur: the slot for the next try (the worse one)
   cur = 1;
   num_modes -= 2;
   *num_colors -= 2;
   for(m = 0; m < num_modes; m++){
      for(j = 0; j < blend_count[m][*num_colors]; j++){
         for(e = 0; e < 2; e++)
            for(c = 0; c < 3; c++)
               ends_try[e][c] = blend_weights[m*2 + *num_colors][j][e][0]*ends_in[0][c] +
                  blend_weights[m*2 + *num_colors][j][e][1]*ends_in[1][c];
         mode[cur] = m;
         try_err[cur] = RefineEnds(m + 3, num_points, points, weights, scale, ends_try, try_ends[cur],
            try_indices[cur]);
         if(try_err[cur] < try_err[1 - cur])
            cur = 1 - cur;
      }
   }
   cur = 1 - cur;
   for(n = 0; n < num_points; n++)
      indices[n] = try_indices[cur][n];
   memcpy(ends, try_ends[cur], sizeof(try_ends[cur]));
   *num_colors = mode[cur] + 3;
   return try_err[cur];
}

//----------------------------
                              //better 565 end colors near ends_in: for each channel 2 roundings of each end
                              // value (4 combinations), all 64 combinations of the 3 channels are tried with
                              // num_colors colors; writes the end values and the color index of each point,
                              // returns the error
// LS3DF 0x10084980
static double RefineEnds(int num_colors, int num_points, double (*points)[3], double *weights, double *scale,
   double (*ends_in)[3], int (*ends)[3], int *indices){

   int comb[3][4][4];         //[channel][end combination][end values, then the colors between]
   int c, k, r, m, n, i, q, step, mask, best, idx;
   double *e0, *e1, *e2, *p, *c0, *c1, *c2;
   double err, min, e, a, b, m01;

   for(c = 0; c < 3; c++){
      step = 1 << (8 - refine_bits[c]);
      mask = 0x100 - step;
      for(k = 0; k < 2; k++){
         if(scale[c] != 0.0)
            refine_x = (ends_in[k][c] / scale[c] * 255.0);
         else
            refine_x = 0.0;
         q = (int)floor(refine_x);
         if(q < 0)
            q = 0;
         else
         if(q >= 256)
            q = mask;
         q &= mask;
         if(!((q >> refine_bits[c]) + q <= refine_x) && q - step >= 0)
            q -= step;
         comb[c][0][k] = comb[c][1 + k][k] = (q >> refine_bits[c]) + q;
         if(q + step < 256)
            q += step;
         comb[c][2 - k][k] = comb[c][3][k] = (q >> refine_bits[c]) + q;
      }
   }
                              //colors of each end combination and their error for each point
   if(num_colors == 3){
      for(c = 0; c < 3; c++){
         for(r = 0; r < 4; r++){
            comb[c][r][2] = (comb[c][r][0] + comb[c][r][1]) / 2;
            for(m = 0; m < 3; m++)
               comb_colors[c][r][m] = comb[c][r][m] * scale[c] * (1.0/255.0);
            p = comb_err[c][r];
            for(n = 0; n < num_points; n++){
               *p++ = (points[n][c] - comb_colors[c][r][0]) * (points[n][c] - comb_colors[c][r][0]) * weights[n];
                              //the brackets give LS3DF's factor order (VC6's symbol numbering)
               *p++ = (points[n][c] - comb_colors[c][r][1]) * ((points[n][c] - comb_colors[c][r][1]) * weights[n]);
               *p++ = (points[n][c] - comb_colors[c][r][2]) * (points[n][c] - comb_colors[c][r][2]) * weights[n];
            }
         }
      }
   }else
   if(num_colors == 4){
      for(c = 0; c < 3; c++){
         for(r = 0; r < 4; r++){
            comb[c][r][2] = (comb[c][r][0]*2 + comb[c][r][1] + 1) / 3;
            comb[c][r][3] = (comb[c][r][1]*2 + comb[c][r][0] + 1) / 3;
            for(m = 0; m < 4; m++)
               comb_colors[c][r][m] = comb[c][r][m] * scale[c] * (1.0/255.0);
            p = comb_err[c][r];
            for(n = 0; n < num_points; n++){
               *p++ = (points[n][c] - comb_colors[c][r][0]) * (points[n][c] - comb_colors[c][r][0]) * weights[n];
               *p++ = (points[n][c] - comb_colors[c][r][1]) * (points[n][c] - comb_colors[c][r][1]) * weights[n];
               *p++ = (points[n][c] - comb_colors[c][r][2]) * (points[n][c] - comb_colors[c][r][2]) * weights[n];
               *p++ = (points[n][c] - comb_colors[c][r][3]) * (points[n][c] - comb_colors[c][r][3]) * weights[n];
            }
         }
      }
   }
                              //the best of the 64 combinations of the 3 channels
   if(num_colors == 4){
      best = -1;
      refine_min = (scale[2]*scale[2] + scale[1]*scale[1] + scale[0]*scale[0]) * 32.0;
      for(i = 0; i < 64; i++){
         e0 = comb_err[0][i & 3];
         e1 = comb_err[1][(i >> 2) & 3];
         e2 = comb_err[2][i >> 4];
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
         if(err < refine_min){
            refine_min = err;
            best = i;
         }
      }
   }else
   if(num_colors == 3){
      best = -1;
      refine_min = (scale[2]*scale[2] + scale[1]*scale[1] + scale[0]*scale[0]) * 32.0;
      for(i = 0; i < 64; i++){
         e0 = comb_err[0][i & 3];
         e1 = comb_err[1][(i >> 2) & 3];
         e2 = comb_err[2][i >> 4];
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
         if(err < refine_min){
            refine_min = err;
            best = i;
         }
      }
   }
   c0 = comb_colors[0][best & 3];
   c1 = comb_colors[1][(best >> 2) & 3];
   c2 = comb_colors[2][best >> 4];
   for(c = 0; c < 3; c++)
      for(k = 0; k < 2; k++)
         ends[k][c] = comb[c][(best >> (c << 1)) & 3][k] >> (8 - refine_bits[c]);
   err = 0.0;
   for(n = 0; n < num_points; n++){
      idx = -1;
      min = scale[2]*scale[2] + scale[1]*scale[1] + scale[0]*scale[0];
      min += min;
      for(m = 0; m < num_colors; m++){
         e = ((points[n][0] - c0[m])*(points[n][0] - c0[m]) + (points[n][1] - c1[m])*(points[n][1] - c1[m]) +
            (points[n][2] - c2[m])*(points[n][2] - c2[m])) * weights[n];
         if(e < min){
            min = e;
            idx = m;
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
      alpha_values[0][count[0]++] = block->values[i];
      alpha_values[1][count[1]++] = block->values[i];
      if(block->values[i] != 0.0)
         alpha_values[2][count[2]++] = block->values[i];
      if(block->values[i] != 1.0)
         alpha_values[3][count[3]++] = block->values[i];
      if(block->values[i] != 0.0 && block->values[i] != 1.0)
         alpha_values[4][count[4]++] = block->values[i];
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
         alpha_mode_err[m] = AlphaFit(mode_colors[m], count[m], alpha_values[m], mode_ends[m], mode_indices[m]);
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
      if(try_mode[m] && alpha_mode_err[m] < alpha_mode_err[best])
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
static double AlphaFit(int num_colors, int num_points, double *values, int *ends, int *indices){

   int tries = 64;
   int i, k, j, m1, stable, used, dir, old, pt;
   int counts[8];             //points per level; at the end: the 8-bit levels
   int ext[2][8];
   double step, a, b, emax, aa, ab, bb, det, emax2, scale, one_m, p0, p1, q, r, lo0, hi0, lo1, hi1, z, g;
   double gab, h, f, fh, d, sxx1, s, msx, t2, sxy2, sxx2, num2;

   if(!num_points)
      return 0.0;
   alpha_n = num_points;
   alpha_inv_n = 1.0 / alpha_n;
   alpha_mean = alpha_ends[0] = alpha_ends[1] = values[0];
   *indices = 0;
   for(i = 1; i < num_points; i++){
      if(alpha_ends[0] > values[i])
         alpha_ends[0] = values[i];
      if(alpha_ends[1] < values[i])
         alpha_ends[1] = values[i];
      alpha_mean += values[i];
      *indices = 0;
   }
   alpha_mean *= alpha_inv_n;
   for(i = 0; i < num_points; i++)
      alpha_centered[i] = values[i] - alpha_mean;
   m1 = num_colors - 1;
   alpha_ends[0] = alpha_ends[0] - alpha_mean;
   alpha_ends[1] -= alpha_mean;
again:
   stable = 1;
   if(m1 > 0){
      step = (alpha_ends[1] - alpha_ends[0]) / m1;
      for(k = 0; m1 > k; k++){
         counts[k] = 0;
         alpha_thresholds[k] = (k + 0.5)*step + alpha_ends[0];
      }
   }
   counts[m1] = 0;
   for(i = 0; i < num_points; i++){
      for(k = 0; k < m1; k++)
         if(alpha_centered[i] < alpha_thresholds[k])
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
                              // 0..1 (as BestSplitClamped)
   alpha_sxy = alpha_sx = alpha_sxx = 0.0;
   for(i = 0; i < num_points; i++){
      alpha_sxy += indices[i]*alpha_centered[i];
      alpha_sx += indices[i];
      alpha_sxx += (double)indices[i]*indices[i];
   }
   alpha_sx = alpha_sx * alpha_inv_n;
   alpha_sxx = alpha_sxx - (alpha_sx*alpha_sx*alpha_n);
   a = -alpha_sx;
   emax = num_colors - 1.0;
   b = emax - alpha_sx;
   aa = alpha_n*a*a + alpha_sxx;
   ab = alpha_n*b*a + alpha_sxx;
   emax2 = emax*emax;
   bb = alpha_n*b*b + alpha_sxx;
   det = aa*bb;
   scale = emax2*alpha_sxx*det*det;
   p0 = -(alpha_sxx*alpha_mean);
   one_m = 1.0 - alpha_mean;
   q = alpha_sxy*a;
   r = alpha_sxy*b;
   p1 = one_m*alpha_sxx;
   lo1 = (p0 - r)*aa;
   hi0 = p1 - q;
   lo0 = p0 - q;
   hi1 = (p1 - r)*aa;
   z = CLAMP0(lo0, hi0)*ab;
   lo0 *= det;
   alpha_old_ends[0] = alpha_ends[0];
   hi0 = hi0 * det;
   alpha_old_ends[1] = alpha_ends[1];
   g = CLAMP(z, lo1, hi1);
   gab = g*ab;
   h = g*bb;
   f = CLAMP(gab, lo0, hi0);
   fh = f - h;
   d = h*a - b*f;
   alpha_num = alpha_sxx*fh*fh + d*alpha_n*d - alpha_sxy*alpha_sxy*scale;
   alpha_den = alpha_sxx*scale;
   alpha_ends[0] = (f/det + q)/alpha_sxx;
   alpha_ends[1] = (h/det + r)/alpha_sxx;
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
         if(alpha_centered[ext[0][k]] > alpha_centered[i])
            ext[0][k] = i;
         if(alpha_centered[ext[1][k]] < alpha_centered[i])
            ext[1][k] = i;
      }
   }
   sxx1 = alpha_sxx + 1.0;
   for(dir = 0; dir < 2; dir++){
      s = 1.0;
      if(dir)
         s = -1.0;
      msx = alpha_inv_n*s + alpha_sx;
      t2 = sxx1 - 2.0*alpha_sx*s - alpha_inv_n;
      for(j = dir; j < dir + m1; j++){
         if(!counts[j])
            continue;
         if(counts[j] <= 1 && used <= 2)
            continue;
         pt = ext[1 - dir][j];
         sxy2 = s*alpha_centered[pt] + alpha_sxy;
         a = -msx;
         sxx2 = 2.0*j*s + t2;
         b = emax - msx;
         aa = a*a*alpha_n + sxx2;
         bb = b*b*alpha_n + sxx2;
         ab = b*a*alpha_n + sxx2;
         det = bb*aa;
         scale = emax2*det*det*sxx2;
         p1 = sxx2*one_m;
         p0 = -(alpha_mean*sxx2);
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
         num2 = d*d*alpha_n + fh*fh*sxx2 - scale*sxy2*sxy2;
         scale *= sxx2;
         if(num2*alpha_den < scale*alpha_num){
            alpha_num = num2;
            alpha_ends[0] = (f/det + a*sxy2)/sxx2;
            alpha_den = scale;
            alpha_ends[1] = (h/det + b*sxy2)/sxx2;
            goto again;
         }
      }
   }
done:
   for(k = 0; k < 2; k++){
      counts[k] = (int)floor((alpha_mean + alpha_ends[k])*255.0 + 0.5);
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
   alpha_err = 0.0;
   for(i = 0; i < num_points; i++){
      j = 0;
      for(k = 1; k < num_colors; k++)
         if(fabs(counts[k] - values[i]*255.0) < fabs(counts[j] - values[i]*255.0))
            j = k;
      indices[i] = j;
      d = counts[j] - values[i]*255.0;
      alpha_err += d*d;
   }
   return alpha_err;
}

//----------------------------
