/* Declarations only, so scripts/micro-size.sh can compile micro-jet for bare-metal targets without
 * a C library installed. Nothing is linked: the size report counts micro-jet's own code. */
#define NAN (__builtin_nanf(""))
#define INFINITY (__builtin_inff())
#define HUGE_VAL (__builtin_huge_val())
#define isnan(x) __builtin_isnan(x)
#define isinf(x) __builtin_isinf(x)
#define isfinite(x) __builtin_isfinite(x)
#define signbit(x) __builtin_signbit(x)
double ceil(double); double floor(double); double fabs(double); double fmod(double, double);
double pow(double, double); double round(double); double sqrt(double); double trunc(double);
double log(double); double exp(double); double log10(double); double nearbyint(double); double rint(double);
