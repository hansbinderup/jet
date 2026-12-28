// C implementations of the Jet overloads micro-jet supports (spec/micro.json).
//
// Each function tagged `// jet:op <id>` implements the overload with that id and
// is named microjet__op_<id>. The generator checks that every overload in the profile
// has exactly one tagged function, and the evaluator calls it as
// microjet__op_<id>(vm, args...) with the arguments in signature order:
//
//   bool -> int (0 or 1)    int -> int64_t    double -> double
//
// and wraps nothing: each function returns an microjet__val (use MICROJET__B, MICROJET__I, MICROJET__D).
// To fail, return microjet__fail(vm, "message"); the evaluator stops after the call.
// `&&` and `||` are compiled to jumps, so their functions are never called.
// jet:ide-only:begin
#include "support.h"
// jet:ide-only:end

#define MICROJET__MAX_EXACT 9007199254740991.0 /* 2^53 - 1: ints are exact up to here on every runtime */

static microjet__val microjet__checked_add(microjet__vm* vm, int64_t a, int64_t b) {
    if ((b > 0 && a > INT64_MAX - b) || (b < 0 && a < INT64_MIN - b)) return microjet__fail(vm, "integer overflow");
    return MICROJET__I(a + b);
}

static microjet__val microjet__checked_sub(microjet__vm* vm, int64_t a, int64_t b) {
    if ((b < 0 && a > INT64_MAX + b) || (b > 0 && a < INT64_MIN + b)) return microjet__fail(vm, "integer overflow");
    return MICROJET__I(a - b);
}

#if MICROJET_DOUBLES
/* Ints from doubles must be finite and within +-(2^53 - 1), as in the other runtimes. */
static microjet__val microjet__to_int(microjet__vm* vm, double d, const char* what) {
    if (!isfinite(d) || d > MICROJET__MAX_EXACT || d < -MICROJET__MAX_EXACT) return microjet__failf(vm, "%s: %g is out of range for int", what, d);
    return MICROJET__I((int64_t)d);
}
#endif

/* ---------------------------------------------------------------- logic */

// jet:op logical_or
static microjet__val microjet__op_logical_or(microjet__vm* vm, int a, int b) { (void)vm; return MICROJET__B(a || b); }
// jet:op logical_and
static microjet__val microjet__op_logical_and(microjet__vm* vm, int a, int b) { (void)vm; return MICROJET__B(a && b); }
// jet:op logical_not
static microjet__val microjet__op_logical_not(microjet__vm* vm, int a) { (void)vm; return MICROJET__B(!a); }

/* ---------------------------------------------------------------- equality and order */

// jet:op eq_bool
static microjet__val microjet__op_eq_bool(microjet__vm* vm, int a, int b) { (void)vm; return MICROJET__B(a == b); }
// jet:op eq_int
static microjet__val microjet__op_eq_int(microjet__vm* vm, int64_t a, int64_t b) { (void)vm; return MICROJET__B(a == b); }
// jet:op eq_double
static microjet__val microjet__op_eq_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__B(a == b); }
// jet:op ne_bool
static microjet__val microjet__op_ne_bool(microjet__vm* vm, int a, int b) { (void)vm; return MICROJET__B(a != b); }
// jet:op ne_int
static microjet__val microjet__op_ne_int(microjet__vm* vm, int64_t a, int64_t b) { (void)vm; return MICROJET__B(a != b); }
// jet:op ne_double
static microjet__val microjet__op_ne_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__B(a != b); }

// jet:op lt_int
static microjet__val microjet__op_lt_int(microjet__vm* vm, int64_t a, int64_t b) { (void)vm; return MICROJET__B(a < b); }
// jet:op lt_double
static microjet__val microjet__op_lt_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__B(a < b); }
// jet:op le_int
static microjet__val microjet__op_le_int(microjet__vm* vm, int64_t a, int64_t b) { (void)vm; return MICROJET__B(a <= b); }
// jet:op le_double
static microjet__val microjet__op_le_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__B(a <= b); }
// jet:op gt_int
static microjet__val microjet__op_gt_int(microjet__vm* vm, int64_t a, int64_t b) { (void)vm; return MICROJET__B(a > b); }
// jet:op gt_double
static microjet__val microjet__op_gt_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__B(a > b); }
// jet:op ge_int
static microjet__val microjet__op_ge_int(microjet__vm* vm, int64_t a, int64_t b) { (void)vm; return MICROJET__B(a >= b); }
// jet:op ge_double
static microjet__val microjet__op_ge_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__B(a >= b); }

/* ---------------------------------------------------------------- arithmetic */

// jet:op add_int
static microjet__val microjet__op_add_int(microjet__vm* vm, int64_t a, int64_t b) { return microjet__checked_add(vm, a, b); }
// jet:op add_double
static microjet__val microjet__op_add_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__D(a + b); }
// jet:op sub_int
static microjet__val microjet__op_sub_int(microjet__vm* vm, int64_t a, int64_t b) { return microjet__checked_sub(vm, a, b); }
// jet:op sub_double
static microjet__val microjet__op_sub_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__D(a - b); }

// jet:op mul_int
static microjet__val microjet__op_mul_int(microjet__vm* vm, int64_t a, int64_t b) {
    if (a > 0) {
        if (b > 0 ? a > INT64_MAX / b : b < INT64_MIN / a) return microjet__fail(vm, "integer overflow");
    } else if (a < 0) {
        if (b > 0 ? a < INT64_MIN / b : b < INT64_MAX / a) return microjet__fail(vm, "integer overflow");
    }
    return MICROJET__I(a * b);
}
// jet:op mul_double
static microjet__val microjet__op_mul_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__D(a * b); }

// jet:op div_int
static microjet__val microjet__op_div_int(microjet__vm* vm, int64_t a, int64_t b) {
    if (b == 0) return microjet__fail(vm, "division by zero");
    if (a == INT64_MIN && b == -1) return microjet__fail(vm, "integer overflow");
    return MICROJET__I(a / b); /* truncates toward zero */
}
// jet:op div_double
static microjet__val microjet__op_div_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__D(a / b); }

// jet:op mod_int
static microjet__val microjet__op_mod_int(microjet__vm* vm, int64_t a, int64_t b) {
    if (b == 0) return microjet__fail(vm, "modulo by zero");
    if (b == -1) return MICROJET__I(0);
    return MICROJET__I(a % b); /* sign of a */
}
// jet:op mod_double
static microjet__val microjet__op_mod_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__D(fmod(a, b)); }

// jet:op neg_int
static microjet__val microjet__op_neg_int(microjet__vm* vm, int64_t a) { return microjet__checked_sub(vm, 0, a); }
// jet:op neg_double
static microjet__val microjet__op_neg_double(microjet__vm* vm, double a) { (void)vm; return MICROJET__D(-a); }

/* ---------------------------------------------------------------- math */

// jet:op abs_int
static microjet__val microjet__op_abs_int(microjet__vm* vm, int64_t a) { return a < 0 ? microjet__checked_sub(vm, 0, a) : MICROJET__I(a); }
// jet:op abs_double
static microjet__val microjet__op_abs_double(microjet__vm* vm, double a) { (void)vm; return MICROJET__D(fabs(a)); }

#if MICROJET_DOUBLES
static double microjet__min_double(double a, double b) { return isnan(a) || isnan(b) ? (double)NAN : (a < b ? a : b); }
static double microjet__max_double(double a, double b) { return isnan(a) || isnan(b) ? (double)NAN : (a > b ? a : b); }
#endif

// jet:op min_int
static microjet__val microjet__op_min_int(microjet__vm* vm, int64_t a, int64_t b) { (void)vm; return MICROJET__I(a < b ? a : b); }
// jet:op min_double
static microjet__val microjet__op_min_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__D(microjet__min_double(a, b)); }
// jet:op max_int
static microjet__val microjet__op_max_int(microjet__vm* vm, int64_t a, int64_t b) { (void)vm; return MICROJET__I(a > b ? a : b); }
// jet:op max_double
static microjet__val microjet__op_max_double(microjet__vm* vm, double a, double b) { (void)vm; return MICROJET__D(microjet__max_double(a, b)); }

// jet:op clamp_int
static microjet__val microjet__op_clamp_int(microjet__vm* vm, int64_t x, int64_t lo, int64_t hi) {
    if (lo > hi) return microjet__fail(vm, "clamp: lo is greater than hi");
    return MICROJET__I(x < lo ? lo : x > hi ? hi : x);
}
// jet:op clamp_double
static microjet__val microjet__op_clamp_double(microjet__vm* vm, double x, double lo, double hi) {
    if (lo > hi) return microjet__fail(vm, "clamp: lo is greater than hi");
    return MICROJET__D(microjet__max_double(lo, microjet__min_double(x, hi)));
}

// jet:op floor_to_int
static microjet__val microjet__op_floor_to_int(microjet__vm* vm, double x) { return microjet__to_int(vm, floor(x), "floor"); }
// jet:op ceil_to_int
static microjet__val microjet__op_ceil_to_int(microjet__vm* vm, double x) { return microjet__to_int(vm, ceil(x), "ceil"); }
// jet:op round_to_int
static microjet__val microjet__op_round_to_int(microjet__vm* vm, double x) { return microjet__to_int(vm, round(x), "round"); } /* halves away from zero */
// jet:op round_digits
static microjet__val microjet__op_round_digits(microjet__vm* vm, double x, int64_t n) {
    double f, r;
    if (n < -15 || n > 15) return microjet__fail(vm, "round: decimal places out of range (-15..15)");
    f = pow(10.0, (double)(n < 0 ? -n : n));
    r = n >= 0 ? round(x * f) / f : round(x / f) * f;
    return MICROJET__D(r == 0 ? 0.0 : r);
}

// jet:op pow_int
static microjet__val microjet__op_pow_int(microjet__vm* vm, int64_t a, int64_t b) {
    int64_t base = a, e = b;
    microjet__val r = MICROJET__I(1);
    if (b < 0) return microjet__fail(vm, "pow: negative exponent for int; use a double");
    for (; e > 0; e /= 2) {
        if (e % 2 == 1) {
            r = microjet__op_mul_int(vm, r.i, base);
            if (vm->failed) return r;
        }
        if (e > 1) {
            microjet__val sq = microjet__op_mul_int(vm, base, base);
            if (vm->failed) return sq;
            base = sq.i;
        }
    }
    return r;
}
// jet:op pow_double
static microjet__val microjet__op_pow_double(microjet__vm* vm, double a, double b) {
    (void)vm;
    /* As in JavaScript: a nan exponent, or 1 to an infinite power, is nan (C's pow gives 1). */
    if (isnan(b) || (fabs(a) == 1 && isinf(b))) return MICROJET__D((double)NAN);
    return MICROJET__D(pow(a, b));
}

// jet:op sqrt_double
static microjet__val microjet__op_sqrt_double(microjet__vm* vm, double a) {
    if (a < 0) return microjet__fail(vm, "sqrt of negative number");
    return MICROJET__D(sqrt(a));
}

/* ---------------------------------------------------------------- conversions */

// jet:op int_of_int
static microjet__val microjet__op_int_of_int(microjet__vm* vm, int64_t a) { (void)vm; return MICROJET__I(a); }
// jet:op int_of_double
static microjet__val microjet__op_int_of_double(microjet__vm* vm, double d) { return microjet__to_int(vm, trunc(d), "int"); }
// jet:op double_of_double
static microjet__val microjet__op_double_of_double(microjet__vm* vm, double d) { (void)vm; return MICROJET__D(d); }

/* ---------------------------------------------------------------- dates
 * Times are Unix seconds (int), read in UTC, proleptic Gregorian calendar, years 0000-9999.
 * Conversions follow Howard Hinnant's days_from_civil. */

#define MICROJET__DAY ((int64_t)86400)
#define MICROJET__MIN_TIME ((int64_t)-62167219200) /* 0000-01-01T00:00:00Z */
#define MICROJET__MAX_TIME ((int64_t)253402300799) /* 9999-12-31T23:59:59Z */

#if MICROJET_DATES
static int64_t microjet__fdiv(int64_t a, int64_t b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0))); }
static int64_t microjet__fmod(int64_t a, int64_t b) { return a - b * microjet__fdiv(a, b); }
static int microjet__is_leap(int64_t y) { return y % 4 == 0 && (y % 100 != 0 || y % 400 == 0); }
static int64_t microjet__month_days(int64_t y, int64_t m) {
    static const int64_t days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    return m == 2 && microjet__is_leap(y) ? 29 : days[m - 1];
}

static int64_t microjet__days_from_civil(int64_t y, int64_t m, int64_t d) {
    int64_t era, yoe, doy, doe;
    y -= m <= 2 ? 1 : 0;
    era = microjet__fdiv(y, 400);
    yoe = y - era * 400;
    doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

/* Year, month and day of a time; fails outside years 0000-9999. */
static int microjet__civil(microjet__vm* vm, int64_t t, const char* what, int64_t out[3]) {
    int64_t z, era, doe, yoe, doy, mp;
    if (t < MICROJET__MIN_TIME || t > MICROJET__MAX_TIME) {
        char text[21];
        microjet__i64(t, text);
        microjet__failf(vm, "%s: time %s is outside years 0000-9999", what, text);
        return -1;
    }
    z = microjet__fdiv(t, MICROJET__DAY) + 719468;
    era = microjet__fdiv(z, 146097);
    doe = z - era * 146097;
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    out[2] = doy - (153 * mp + 2) / 5 + 1;
    out[1] = mp < 10 ? mp + 3 : mp - 9;
    out[0] = yoe + era * 400 + (out[1] <= 2 ? 1 : 0);
    return 0;
}
#endif

// jet:op year
static microjet__val microjet__op_year(microjet__vm* vm, int64_t t) {
    int64_t c[3];
    return microjet__civil(vm, t, "year()", c) ? MICROJET__I(0) : MICROJET__I(c[0]);
}
// jet:op month
static microjet__val microjet__op_month(microjet__vm* vm, int64_t t) {
    int64_t c[3];
    return microjet__civil(vm, t, "month()", c) ? MICROJET__I(0) : MICROJET__I(c[1]);
}
// jet:op day
static microjet__val microjet__op_day(microjet__vm* vm, int64_t t) {
    int64_t c[3];
    return microjet__civil(vm, t, "day()", c) ? MICROJET__I(0) : MICROJET__I(c[2]);
}
// jet:op hour
static microjet__val microjet__op_hour(microjet__vm* vm, int64_t t) { (void)vm; return MICROJET__I(microjet__fmod(t, MICROJET__DAY) / 3600); }
// jet:op minute
static microjet__val microjet__op_minute(microjet__vm* vm, int64_t t) { (void)vm; return MICROJET__I(microjet__fmod(t, 3600) / 60); }
// jet:op second
static microjet__val microjet__op_second(microjet__vm* vm, int64_t t) { (void)vm; return MICROJET__I(microjet__fmod(t, 60)); }
// jet:op weekday
static microjet__val microjet__op_weekday(microjet__vm* vm, int64_t t) { (void)vm; return MICROJET__I(microjet__fmod(microjet__fdiv(t, MICROJET__DAY) + 3, 7) + 1); } /* 1970-01-01 was a Thursday */

// jet:op add_days
static microjet__val microjet__op_add_days(microjet__vm* vm, int64_t t, int64_t n) {
    microjet__val days = microjet__op_mul_int(vm, n, MICROJET__DAY);
    return vm->failed ? days : microjet__checked_add(vm, t, days.i);
}

// jet:op add_months
static microjet__val microjet__op_add_months(microjet__vm* vm, int64_t t, int64_t n) {
    int64_t c[3], total, ny, nm, d;
    if (microjet__civil(vm, t, "add_months()", c)) return MICROJET__I(0);
    if (n < -120000 || n > 120000) return microjet__fail(vm, "add_months(): result is outside years 0000-9999");
    total = c[0] * 12 + (c[1] - 1) + n;
    ny = microjet__fdiv(total, 12);
    nm = microjet__fmod(total, 12) + 1;
    if (ny < 0 || ny > 9999) return microjet__fail(vm, "add_months(): result is outside years 0000-9999");
    d = c[2] < microjet__month_days(ny, nm) ? c[2] : microjet__month_days(ny, nm);
    return MICROJET__I(microjet__days_from_civil(ny, nm, d) * MICROJET__DAY + microjet__fmod(t, MICROJET__DAY));
}

// jet:op days_between
static microjet__val microjet__op_days_between(microjet__vm* vm, int64_t a, int64_t b) { (void)vm; return MICROJET__I(microjet__fdiv(b, MICROJET__DAY) - microjet__fdiv(a, MICROJET__DAY)); }

/* ---------------------------------------------------------------- lists
 * A list is a pointer to its length (p[0].i) followed by its items. New lists come from the
 * run's arena through microjet__list_new, which fails the evaluation when the arena is full. */

// jet:op in_bool
static microjet__val microjet__op_in_bool(microjet__vm* vm, int x, const microjet__val* xs) {
    int64_t k;
    (void)vm;
    for (k = 1; k <= MICROJET__LEN(xs); ++k)
        if (xs[k].b == x) return MICROJET__B(1);
    return MICROJET__B(0);
}
// jet:op in_int
static microjet__val microjet__op_in_int(microjet__vm* vm, int64_t x, const microjet__val* xs) {
    int64_t k;
    (void)vm;
    for (k = 1; k <= MICROJET__LEN(xs); ++k)
        if (xs[k].i == x) return MICROJET__B(1);
    return MICROJET__B(0);
}
// jet:op in_double
static microjet__val microjet__op_in_double(microjet__vm* vm, double x, const microjet__val* xs) {
    int64_t k;
    (void)vm;
    for (k = 1; k <= MICROJET__LEN(xs); ++k)
        if (xs[k].d == x) return MICROJET__B(1);
    return MICROJET__B(0);
}

#if MICROJET_LISTS
/* A copy of xs[from, from + n). */
static microjet__val microjet__slice(microjet__vm* vm, const microjet__val* xs, int64_t from, int64_t n) {
    microjet__val* out = microjet__list_new(vm, n);
    if (!out) return MICROJET__I(0);
    if (n) memcpy(out + 1, xs + 1 + from, (size_t)n * sizeof(microjet__val));
    return MICROJET__L(out);
}
#endif

// jet:op concat_list
static microjet__val microjet__op_concat_list(microjet__vm* vm, const microjet__val* a, const microjet__val* b) {
    microjet__val* out = microjet__list_new(vm, MICROJET__LEN(a) + MICROJET__LEN(b));
    if (!out) return MICROJET__I(0);
    if (MICROJET__LEN(a)) memcpy(out + 1, a + 1, (size_t)MICROJET__LEN(a) * sizeof(microjet__val));
    if (MICROJET__LEN(b)) memcpy(out + 1 + MICROJET__LEN(a), b + 1, (size_t)MICROJET__LEN(b) * sizeof(microjet__val));
    return MICROJET__L(out);
}

// jet:op index
static microjet__val microjet__op_index(microjet__vm* vm, const microjet__val* xs, int64_t i) {
    if (i < 0 || i >= MICROJET__LEN(xs)) {
        char a[21], b[21];
        microjet__i64(i, a);
        microjet__i64(MICROJET__LEN(xs), b);
        return microjet__failf(vm, "index %s out of range for list of size %s", a, b);
    }
    return xs[1 + i];
}

// jet:op size
static microjet__val microjet__op_size(microjet__vm* vm, const microjet__val* xs) { (void)vm; return MICROJET__I(MICROJET__LEN(xs)); }

// jet:op sum_int
static microjet__val microjet__op_sum_int(microjet__vm* vm, const microjet__val* xs) {
    microjet__val s = MICROJET__I(0);
    int64_t k;
    for (k = 1; k <= MICROJET__LEN(xs) && !vm->failed; ++k) s = microjet__checked_add(vm, s.i, xs[k].i);
    return s;
}
// jet:op sum_double
static microjet__val microjet__op_sum_double(microjet__vm* vm, const microjet__val* xs) {
    double s = 0;
    int64_t k;
    (void)vm;
    for (k = 1; k <= MICROJET__LEN(xs); ++k) s += xs[k].d;
    return MICROJET__D(s);
}

/* map, filter, all, any, count and sort_by run their lambda as a loop in the evaluator
 * (see MICROJET__I_ITER_*), so these are never called. */
// jet:op map
static microjet__val microjet__op_map(microjet__vm* vm, const microjet__val* xs, microjet__val f) { (void)f; (void)xs; return microjet__fail(vm, "map"); }
// jet:op filter
static microjet__val microjet__op_filter(microjet__vm* vm, const microjet__val* xs, microjet__val f) { (void)f; (void)xs; return microjet__fail(vm, "filter"); }
// jet:op all
static microjet__val microjet__op_all(microjet__vm* vm, const microjet__val* xs, microjet__val f) { (void)f; (void)xs; return microjet__fail(vm, "all"); }
// jet:op any
static microjet__val microjet__op_any(microjet__vm* vm, const microjet__val* xs, microjet__val f) { (void)f; (void)xs; return microjet__fail(vm, "any"); }
// jet:op count
static microjet__val microjet__op_count(microjet__vm* vm, const microjet__val* xs, microjet__val f) { (void)f; (void)xs; return microjet__fail(vm, "count"); }
// jet:op sort_by
static microjet__val microjet__op_sort_by(microjet__vm* vm, const microjet__val* xs, microjet__val f) { (void)f; (void)xs; return microjet__fail(vm, "sort_by"); }

#if MICROJET_LISTS
static const microjet__val* microjet__non_empty(microjet__vm* vm, const microjet__val* xs, const char* what) {
    if (MICROJET__LEN(xs) == 0) {
        microjet__failf(vm, "%s: empty list", what);
        return NULL;
    }
    return xs;
}
#endif

// jet:op first
static microjet__val microjet__op_first(microjet__vm* vm, const microjet__val* xs) {
    return microjet__non_empty(vm, xs, "first()") ? xs[1] : MICROJET__I(0);
}
// jet:op last
static microjet__val microjet__op_last(microjet__vm* vm, const microjet__val* xs) {
    return microjet__non_empty(vm, xs, "last()") ? xs[MICROJET__LEN(xs)] : MICROJET__I(0);
}
// jet:op reverse
static microjet__val microjet__op_reverse(microjet__vm* vm, const microjet__val* xs) {
    int64_t n = MICROJET__LEN(xs), k;
    microjet__val* out = microjet__list_new(vm, n);
    if (!out) return MICROJET__I(0);
    for (k = 0; k < n; ++k) out[1 + k] = xs[n - k];
    return MICROJET__L(out);
}
// jet:op take
static microjet__val microjet__op_take(microjet__vm* vm, const microjet__val* xs, int64_t n) {
    if (n < 0) {
        char a[21];
        microjet__i64(n, a);
        return microjet__failf(vm, "take(): negative count %s", a);
    }
    return microjet__slice(vm, xs, 0, n < MICROJET__LEN(xs) ? n : MICROJET__LEN(xs));
}
// jet:op skip
static microjet__val microjet__op_skip(microjet__vm* vm, const microjet__val* xs, int64_t n) {
    if (n < 0) {
        char a[21];
        microjet__i64(n, a);
        return microjet__failf(vm, "skip(): negative count %s", a);
    }
    if (n > MICROJET__LEN(xs)) n = MICROJET__LEN(xs);
    return microjet__slice(vm, xs, n, MICROJET__LEN(xs) - n);
}

#if MICROJET_STRINGS || MICROJET_LISTS
/* Strings order by their bytes, i.e. by code point. */
static int microjet__scmp(const microjet__val* a, const microjet__val* b) {
    size_t an = (size_t)MICROJET__LEN(a), bn = (size_t)MICROJET__LEN(b);
    int c = memcmp(MICROJET__SDATA(a), MICROJET__SDATA(b), an < bn ? an : bn);
    return c ? c : an < bn ? -1 : an > bn;
}
#endif

#if MICROJET_LISTS
/* Ascending order: ints, doubles with NaN last, or strings by bytes. */
static int microjet__before(microjet__val a, microjet__val b, int order) {
    double x, y;
    if (order == MICROJET__ORDER_STRING) return microjet__scmp(a.p, b.p) < 0;
    if (order == MICROJET__ORDER_INT) return a.i < b.i;
    x = a.d;
    y = b.d;
    if (x != x) return 0;
    return y != y || x < y;
}

/* Stable sort of keys[1..n] (and items[1..n] alongside, if not NULL): a bottom-up merge sort,
 * no recursion, with scratch space from the arena. Returns 0, or -1 when the arena is full. */
static int microjet__sort(microjet__vm* vm, microjet__val* keys, microjet__val* items, int64_t n, int order) {
    microjet__arena before = vm->heap; /* the scratch space goes back at the end */
    microjet__val *tk = microjet__list_new(vm, n), *ti = items ? microjet__list_new(vm, n) : NULL;
    int64_t width, lo;
    if (!tk || (items && !ti)) return -1;
    for (width = 1; width < n; width *= 2) {
        for (lo = 0; lo < n; lo += 2 * width) {
            int64_t mid = lo + width < n ? lo + width : n, hi = lo + 2 * width < n ? lo + 2 * width : n;
            int64_t i = lo, j = mid, o = lo;
            while (i < mid || j < hi) {
                int right = i == mid || (j < hi && microjet__before(keys[1 + j], keys[1 + i], order));
                int64_t from = right ? j++ : i++;
                tk[1 + o] = keys[1 + from];
                if (items) ti[1 + o] = items[1 + from];
                ++o;
            }
        }
        memcpy(keys + 1, tk + 1, (size_t)n * sizeof(microjet__val));
        if (items) memcpy(items + 1, ti + 1, (size_t)n * sizeof(microjet__val));
    }
    microjet__drop(&vm->heap, MICROJET__CHUNK(before));
    vm->heap.used = before.used;
    return 0;
}
#endif

#if MICROJET_LISTS
static microjet__val microjet__sorted(microjet__vm* vm, const microjet__val* xs, int order) {
    microjet__val out = microjet__slice(vm, xs, 0, MICROJET__LEN(xs));
    if (vm->failed || microjet__sort(vm, (microjet__val*)out.p, NULL, MICROJET__LEN(xs), order)) return MICROJET__I(0);
    return out;
}

#endif
// jet:op sort_int
static microjet__val microjet__op_sort_int(microjet__vm* vm, const microjet__val* xs) { return microjet__sorted(vm, xs, MICROJET__ORDER_INT); }
// jet:op sort_double
static microjet__val microjet__op_sort_double(microjet__vm* vm, const microjet__val* xs) { return microjet__sorted(vm, xs, MICROJET__ORDER_DOUBLE); }

#if MICROJET_LISTS
/* Keeps the first of each value. Equal means ==, except that NaN equals NaN. */
static microjet__val microjet__unique(microjet__vm* vm, const microjet__val* xs, int kind) {
    microjet__val* out = microjet__list_new(vm, MICROJET__LEN(xs));
    int64_t k, j, n = 0;
    if (!out) return MICROJET__I(0);
    for (k = 1; k <= MICROJET__LEN(xs); ++k) {
        int seen = 0;
        for (j = 1; j <= n && !seen; ++j) {
            if (kind == 1) seen = out[j].b == xs[k].b;
            else if (kind == 2) seen = out[j].i == xs[k].i;
            else if (kind == 4) seen = microjet__scmp(out[j].p, xs[k].p) == 0;
            else seen = out[j].d == xs[k].d || (out[j].d != out[j].d && xs[k].d != xs[k].d);
        }
        if (!seen) out[++n] = xs[k];
    }
    out[0].i = n;
    if ((unsigned char*)(out + 1 + MICROJET__LEN(xs)) == vm->heap.base + vm->heap.used) /* the room it didn't use goes back */
        vm->heap.used = (size_t)((unsigned char*)(out + 1 + n) - vm->heap.base);
    return MICROJET__L(out);
}
#endif

// jet:op distinct_bool
static microjet__val microjet__op_distinct_bool(microjet__vm* vm, const microjet__val* xs) { return microjet__unique(vm, xs, 1); }
// jet:op distinct_int
static microjet__val microjet__op_distinct_int(microjet__vm* vm, const microjet__val* xs) { return microjet__unique(vm, xs, 2); }
// jet:op distinct_double
static microjet__val microjet__op_distinct_double(microjet__vm* vm, const microjet__val* xs) { return microjet__unique(vm, xs, 3); }

// jet:op avg_int
static microjet__val microjet__op_avg_int(microjet__vm* vm, const microjet__val* xs) {
    microjet__val s = MICROJET__I(0);
    int64_t k;
    if (!microjet__non_empty(vm, xs, "avg()")) return s;
    for (k = 1; k <= MICROJET__LEN(xs) && !vm->failed; ++k) s = microjet__op_add_int(vm, s.i, xs[k].i);
    return MICROJET__D((double)s.i / (double)MICROJET__LEN(xs));
}
// jet:op avg_double
static microjet__val microjet__op_avg_double(microjet__vm* vm, const microjet__val* xs) {
    double s = 0;
    int64_t k;
    if (!microjet__non_empty(vm, xs, "avg()")) return MICROJET__I(0);
    for (k = 1; k <= MICROJET__LEN(xs); ++k) s += xs[k].d;
    return MICROJET__D(s / (double)MICROJET__LEN(xs));
}

#if MICROJET_LISTS
static microjet__val microjet__extreme_int(microjet__vm* vm, const microjet__val* xs, const char* what, int max) {
    int64_t m, k;
    if (!microjet__non_empty(vm, xs, what)) return MICROJET__I(0);
    m = xs[1].i;
    for (k = 2; k <= MICROJET__LEN(xs); ++k)
        if (max ? xs[k].i > m : xs[k].i < m) m = xs[k].i;
    return MICROJET__I(m);
}
#endif

#if MICROJET_LISTS && MICROJET_DOUBLES
/* NaN anywhere makes the result NaN. */
static microjet__val microjet__extreme(microjet__vm* vm, const microjet__val* xs, const char* what, int max) {
    double m;
    int64_t k;
    if (!microjet__non_empty(vm, xs, what)) return MICROJET__I(0);
    m = xs[1].d;
    for (k = 1; k <= MICROJET__LEN(xs); ++k) {
        double v = xs[k].d;
        if (m != m || v != v) m = (double)NAN;
        else m = max ? (m > v ? m : v) : (m < v ? m : v);
    }
    return MICROJET__D(m);
}
#endif

// jet:op min_list_int
static microjet__val microjet__op_min_list_int(microjet__vm* vm, const microjet__val* xs) { return microjet__extreme_int(vm, xs, "min()", 0); }
// jet:op min_list_double
static microjet__val microjet__op_min_list_double(microjet__vm* vm, const microjet__val* xs) { return microjet__extreme(vm, xs, "min()", 0); }
// jet:op max_list_int
static microjet__val microjet__op_max_list_int(microjet__vm* vm, const microjet__val* xs) { return microjet__extreme_int(vm, xs, "max()", 1); }
// jet:op max_list_double
static microjet__val microjet__op_max_list_double(microjet__vm* vm, const microjet__val* xs) { return microjet__extreme(vm, xs, "max()", 1); }

/* ---------------------------------------------------------------- strings
 * Strings are UTF-8. Positions and lengths count Unicode code points. */

#define MICROJET__SLEN(p) ((size_t)MICROJET__LEN(p))

#if MICROJET_STRINGS
/* Byte offset of code point number cp (cp may equal the length: the end). */
static size_t microjet__byte_offset(const char* s, size_t n, int64_t cp) {
    size_t i = 0;
    for (; i < n; ++i)
        if (!microjet__is_continuation(s[i]) && cp-- == 0) return i;
    return i;
}

/* Where `part` first occurs in s at or after `from`, or (size_t)-1. */
static size_t microjet__find(const char* s, size_t n, const char* part, size_t pn, size_t from) {
    size_t i;
    if (pn > n) return (size_t)-1;
    for (i = from; i + pn <= n; ++i)
        if (memcmp(s + i, part, pn) == 0) return i;
    return (size_t)-1;
}

/* Counts looking for a text in s, on top of reading both. */
static void microjet__search_work(microjet__vm* vm, const microjet__val* s, const microjet__val* part) {
    uint64_t n = microjet__text_work(part);
    if (n) microjet__spend(vm, n * microjet__text_work(s));
}
#endif

// jet:op eq_string
static microjet__val microjet__op_eq_string(microjet__vm* vm, const microjet__val* a, const microjet__val* b) { (void)vm; return MICROJET__B(microjet__scmp(a, b) == 0); }
// jet:op ne_string
static microjet__val microjet__op_ne_string(microjet__vm* vm, const microjet__val* a, const microjet__val* b) { (void)vm; return MICROJET__B(microjet__scmp(a, b) != 0); }
// jet:op lt_string
static microjet__val microjet__op_lt_string(microjet__vm* vm, const microjet__val* a, const microjet__val* b) { (void)vm; return MICROJET__B(microjet__scmp(a, b) < 0); }
// jet:op le_string
static microjet__val microjet__op_le_string(microjet__vm* vm, const microjet__val* a, const microjet__val* b) { (void)vm; return MICROJET__B(microjet__scmp(a, b) <= 0); }
// jet:op gt_string
static microjet__val microjet__op_gt_string(microjet__vm* vm, const microjet__val* a, const microjet__val* b) { (void)vm; return MICROJET__B(microjet__scmp(a, b) > 0); }
// jet:op ge_string
static microjet__val microjet__op_ge_string(microjet__vm* vm, const microjet__val* a, const microjet__val* b) { (void)vm; return MICROJET__B(microjet__scmp(a, b) >= 0); }

// jet:op in_string
static microjet__val microjet__op_in_string(microjet__vm* vm, const microjet__val* x, const microjet__val* xs) {
    int64_t k;
    (void)vm;
    for (k = 1; k <= MICROJET__LEN(xs); ++k)
        if (microjet__scmp(xs[k].p, x) == 0) return MICROJET__B(1);
    return MICROJET__B(0);
}

// jet:op concat_string
static microjet__val microjet__op_concat_string(microjet__vm* vm, const microjet__val* a, const microjet__val* b) {
    microjet__val* s = microjet__str_new(vm, MICROJET__SLEN(a) + MICROJET__SLEN(b));
    if (!s) return MICROJET__I(0);
    memcpy((char*)(s + 1), MICROJET__SDATA(a), MICROJET__SLEN(a));
    memcpy((char*)(s + 1) + MICROJET__SLEN(a), MICROJET__SDATA(b), MICROJET__SLEN(b));
    return MICROJET__L(s);
}

// jet:op sort_string
static microjet__val microjet__op_sort_string(microjet__vm* vm, const microjet__val* xs) { return microjet__sorted(vm, xs, MICROJET__ORDER_STRING); }
// jet:op distinct_string
static microjet__val microjet__op_distinct_string(microjet__vm* vm, const microjet__val* xs) { return microjet__unique(vm, xs, 4); }

// jet:op join
static microjet__val microjet__op_join(microjet__vm* vm, const microjet__val* xs, const microjet__val* sep) {
    size_t n = 0, at = 0;
    int64_t k;
    microjet__val* s;
    microjet__spend(vm, (uint64_t)MICROJET__LEN(xs) * microjet__text_work(sep));
    if (vm->failed) return MICROJET__I(0);
    for (k = 1; k <= MICROJET__LEN(xs); ++k) n += MICROJET__SLEN(xs[k].p) + (k > 1 ? MICROJET__SLEN(sep) : 0);
    s = microjet__str_new(vm, n);
    if (!s) return MICROJET__I(0);
    for (k = 1; k <= MICROJET__LEN(xs); ++k) {
        if (k > 1) {
            memcpy((char*)(s + 1) + at, MICROJET__SDATA(sep), MICROJET__SLEN(sep));
            at += MICROJET__SLEN(sep);
        }
        memcpy((char*)(s + 1) + at, MICROJET__SDATA(xs[k].p), MICROJET__SLEN(xs[k].p));
        at += MICROJET__SLEN(xs[k].p);
    }
    return MICROJET__L(s);
}

// jet:op length
static microjet__val microjet__op_length(microjet__vm* vm, const microjet__val* s) { (void)vm; return MICROJET__I(microjet__code_points(MICROJET__SDATA(s), MICROJET__SLEN(s))); }

#if MICROJET_STRINGS
static microjet__val microjet__ascii_case(microjet__vm* vm, const microjet__val* s, char lo, char hi, int shift) {
    microjet__val* out = microjet__str_new(vm, MICROJET__SLEN(s));
    size_t i;
    if (!out) return MICROJET__I(0);
    for (i = 0; i < MICROJET__SLEN(s); ++i) {
        char c = MICROJET__SDATA(s)[i];
        ((char*)(out + 1))[i] = c >= lo && c <= hi ? (char)(c + shift) : c;
    }
    return MICROJET__L(out);
}
#endif

// jet:op upper
static microjet__val microjet__op_upper(microjet__vm* vm, const microjet__val* s) { return microjet__ascii_case(vm, s, 'a', 'z', 'A' - 'a'); }
// jet:op lower
static microjet__val microjet__op_lower(microjet__vm* vm, const microjet__val* s) { return microjet__ascii_case(vm, s, 'A', 'Z', 'a' - 'A'); }

#if MICROJET_STRINGS
static int microjet__space(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v'; }
#endif

// jet:op trim
static microjet__val microjet__op_trim(microjet__vm* vm, const microjet__val* s) {
    const char* d = MICROJET__SDATA(s);
    size_t a = 0, b = MICROJET__SLEN(s);
    while (a < b && microjet__space(d[a])) ++a;
    while (b > a && microjet__space(d[b - 1])) --b;
    return microjet__str(vm, d + a, b - a);
}

// jet:op contains
static microjet__val microjet__op_contains(microjet__vm* vm, const microjet__val* s, const microjet__val* part) {
    microjet__search_work(vm, s, part);
    if (vm->failed) return MICROJET__I(0);
    return MICROJET__B(microjet__find(MICROJET__SDATA(s), MICROJET__SLEN(s), MICROJET__SDATA(part), MICROJET__SLEN(part), 0) != (size_t)-1);
}
// jet:op starts_with
static microjet__val microjet__op_starts_with(microjet__vm* vm, const microjet__val* s, const microjet__val* p) {
    (void)vm;
    return MICROJET__B(MICROJET__SLEN(s) >= MICROJET__SLEN(p) && memcmp(MICROJET__SDATA(s), MICROJET__SDATA(p), MICROJET__SLEN(p)) == 0);
}
// jet:op ends_with
static microjet__val microjet__op_ends_with(microjet__vm* vm, const microjet__val* s, const microjet__val* p) {
    (void)vm;
    return MICROJET__B(MICROJET__SLEN(s) >= MICROJET__SLEN(p) &&
                       memcmp(MICROJET__SDATA(s) + MICROJET__SLEN(s) - MICROJET__SLEN(p), MICROJET__SDATA(p), MICROJET__SLEN(p)) == 0);
}
// jet:op index_of
static microjet__val microjet__op_index_of(microjet__vm* vm, const microjet__val* s, const microjet__val* part) {
    size_t at;
    microjet__search_work(vm, s, part);
    if (vm->failed) return MICROJET__I(0);
    at = microjet__find(MICROJET__SDATA(s), MICROJET__SLEN(s), MICROJET__SDATA(part), MICROJET__SLEN(part), 0);
    return MICROJET__I(at == (size_t)-1 ? -1 : microjet__code_points(MICROJET__SDATA(s), at));
}

// jet:op substring
static microjet__val microjet__op_substring(microjet__vm* vm, const microjet__val* s, int64_t start, int64_t end) {
    const char* d = MICROJET__SDATA(s);
    int64_t n = microjet__code_points(d, MICROJET__SLEN(s));
    size_t a, b;
    if (start < 0 || end > n || start > end) {
        char from[21], to[21], len[21];
        microjet__i64(start, from);
        microjet__i64(end, to);
        microjet__i64(n, len);
        return microjet__failf(vm, "substring(%s, %s) out of range for a string of length %s", from, to, len);
    }
    a = microjet__byte_offset(d, MICROJET__SLEN(s), start);
    b = microjet__byte_offset(d, MICROJET__SLEN(s), end);
    return microjet__str(vm, d + a, b - a);
}
// jet:op substring_from
static microjet__val microjet__op_substring_from(microjet__vm* vm, const microjet__val* s, int64_t start) {
    return microjet__op_substring(vm, s, start, microjet__code_points(MICROJET__SDATA(s), MICROJET__SLEN(s)));
}

// jet:op replace
static microjet__val microjet__op_replace(microjet__vm* vm, const microjet__val* s, const microjet__val* from, const microjet__val* to) {
    const char* d = MICROJET__SDATA(s);
    size_t n = MICROJET__SLEN(s), fn = MICROJET__SLEN(from), tn = MICROJET__SLEN(to), count = 0, pos, at, o = 0;
    microjet__val* out;
    if (fn == 0) return microjet__fail(vm, "replace(): empty search string");
    microjet__search_work(vm, s, from);
    if (vm->failed) return MICROJET__I(0);
    for (pos = 0; (at = microjet__find(d, n, MICROJET__SDATA(from), fn, pos)) != (size_t)-1; pos = at + fn) ++count;
    microjet__spend(vm, count * (1 + microjet__text_work(to)));
    if (vm->failed) return MICROJET__I(0);
    out = microjet__str_new(vm, n - count * fn + count * tn);
    if (!out) return MICROJET__I(0);
    for (pos = 0; (at = microjet__find(d, n, MICROJET__SDATA(from), fn, pos)) != (size_t)-1; pos = at + fn) {
        memcpy((char*)(out + 1) + o, d + pos, at - pos);
        o += at - pos;
        memcpy((char*)(out + 1) + o, MICROJET__SDATA(to), tn);
        o += tn;
    }
    memcpy((char*)(out + 1) + o, d + pos, n - pos);
    return MICROJET__L(out);
}

// jet:op split
static microjet__val microjet__op_split(microjet__vm* vm, const microjet__val* s, const microjet__val* sep) {
    const char* d = MICROJET__SDATA(s);
    size_t n = MICROJET__SLEN(s), sn = MICROJET__SLEN(sep), pos, at, i;
    int64_t count = 0, k = 0;
    microjet__val* out;
    if (sn == 0) { /* one string per code point */
        count = microjet__code_points(d, n);
        microjet__spend(vm, (uint64_t)count);
        if (vm->failed) return MICROJET__I(0);
        out = microjet__list_new(vm, count);
        if (!out) return MICROJET__I(0);
        for (i = 0; i < n;) {
            size_t j = i + 1;
            while (j < n && microjet__is_continuation(d[j])) ++j;
            out[++k] = microjet__str(vm, d + i, j - i);
            if (vm->failed) return MICROJET__I(0);
            i = j;
        }
        return MICROJET__L(out);
    }
    microjet__search_work(vm, s, sep);
    if (vm->failed) return MICROJET__I(0);
    for (pos = 0; (at = microjet__find(d, n, MICROJET__SDATA(sep), sn, pos)) != (size_t)-1; pos = at + sn) ++count;
    microjet__spend(vm, (uint64_t)count + 1);
    if (vm->failed) return MICROJET__I(0);
    out = microjet__list_new(vm, count + 1);
    if (!out) return MICROJET__I(0);
    for (pos = 0; (at = microjet__find(d, n, MICROJET__SDATA(sep), sn, pos)) != (size_t)-1; pos = at + sn) {
        out[++k] = microjet__str(vm, d + pos, at - pos);
        if (vm->failed) return MICROJET__I(0);
    }
    out[++k] = microjet__str(vm, d + pos, n - pos);
    return vm->failed ? MICROJET__I(0) : MICROJET__L(out);
}

/* ---------------------------------------------------------------- dates as text */

// jet:op time_of_string
static microjet__val microjet__op_time_of_string(microjet__vm* vm, const microjet__val* str) {
    const char* s = MICROJET__SDATA(str);
    size_t n = MICROJET__SLEN(str), i = 0;
    int64_t v[6] = {0, 0, 0, 0, 0, 0}, offset = 0;
    static const int widths[] = {4, 2, 2, 2, 2, 2};
    static const char seps[] = {'-', '-', 0, ':', 0, 0};
    int part, k, ok = 1;
#define MICROJET__DIGITS(dst, count)                                   \
    for (k = 0; k < (count) && ok; ++k, ++i) {                         \
        if (i >= n || s[i] < '0' || s[i] > '9') ok = 0;                \
        else (dst) = (dst) * 10 + (s[i] - '0');                        \
    }
    for (part = 0; part < 3 && ok; ++part) {
        MICROJET__DIGITS(v[part], widths[part]);
        if (ok && seps[part]) {
            if (i >= n || s[i] != seps[part]) ok = 0;
            ++i;
        }
    }
    if (ok && i < n) {
        if (s[i] != 'T' && s[i] != ' ') ok = 0;
        ++i;
        MICROJET__DIGITS(v[3], 2);
        if (ok && (i >= n || s[i] != ':')) ok = 0;
        ++i;
        MICROJET__DIGITS(v[4], 2);
        if (ok && i < n && s[i] == ':') {
            ++i;
            MICROJET__DIGITS(v[5], 2);
            if (ok && i < n && s[i] == '.') {
                size_t start = ++i;
                while (i < n && s[i] >= '0' && s[i] <= '9') ++i;
                if (i == start) ok = 0;
            }
        }
        if (ok && i < n) {
            if (s[i] == 'Z') {
                ++i;
            } else if (s[i] == '+' || s[i] == '-') {
                int64_t sign = s[i] == '-' ? -1 : 1, oh = 0, om = 0;
                ++i;
                MICROJET__DIGITS(oh, 2);
                if (ok && (i >= n || s[i] != ':')) ok = 0;
                ++i;
                MICROJET__DIGITS(om, 2);
                if (oh > 23 || om > 59) ok = 0;
                offset = sign * (oh * 3600 + om * 60);
            } else {
                ok = 0;
            }
        }
        if (i != n) ok = 0;
    }
#undef MICROJET__DIGITS
    if (!ok || v[1] < 1 || v[1] > 12 || v[2] < 1 || v[2] > microjet__month_days(v[0], v[1]) || v[3] > 23 || v[4] > 59 || v[5] > 59)
        return microjet__failf(vm, "time('%.*s'): not an ISO 8601 date such as 2026-12-18 or 2026-12-18T09:30:00Z", (int)(n > 64 ? 64 : n), s);
    return MICROJET__I(microjet__days_from_civil(v[0], v[1], v[2]) * MICROJET__DAY + v[3] * 3600 + v[4] * 60 + v[5] - offset);
}

#if MICROJET_DATES && MICROJET_STRINGS
static microjet__val microjet__format_time(microjet__vm* vm, int64_t t, const char* what, int with_time) {
    int64_t c[3], s = microjet__fmod(t, MICROJET__DAY);
    char buf[32];
    int n;
    if (microjet__civil(vm, t, what, c)) return MICROJET__I(0);
    if (with_time)
        n = snprintf(buf, sizeof buf, "%04d-%02d-%02dT%02d:%02d:%02dZ", (int)c[0], (int)c[1], (int)c[2], (int)(s / 3600), (int)(s / 60 % 60), (int)(s % 60));
    else
        n = snprintf(buf, sizeof buf, "%04d-%02d-%02d", (int)c[0], (int)c[1], (int)c[2]);
    return microjet__str(vm, buf, (size_t)n);
}
#endif

// jet:op date_of_time
static microjet__val microjet__op_date_of_time(microjet__vm* vm, int64_t t) { return microjet__format_time(vm, t, "date()", 0); }
// jet:op datetime_of_time
static microjet__val microjet__op_datetime_of_time(microjet__vm* vm, int64_t t) { return microjet__format_time(vm, t, "datetime()", 1); }

/* ---------------------------------------------------------------- conversions with strings */

// jet:op int_of_string
static microjet__val microjet__op_int_of_string(microjet__vm* vm, const microjet__val* str) {
    const char* s = MICROJET__SDATA(str);
    size_t n = MICROJET__SLEN(str), i = n && (s[0] == '+' || s[0] == '-') ? 1 : 0, j;
    int64_t v = 0;
    int shown = (int)(n > 64 ? 64 : n);
    if (i == n) return microjet__failf(vm, "int: '%.*s' is not an integer", shown, s);
    for (j = i; j < n; ++j)
        if (s[j] < '0' || s[j] > '9') return microjet__failf(vm, "int: '%.*s' is not an integer", shown, s);
    for (j = i; j < n; ++j) {
        v = v * 10 + (s[j] - '0');
        if (v > (int64_t)MICROJET__MAX_EXACT) return microjet__failf(vm, "int: '%.*s' is out of range", shown, s);
    }
    return MICROJET__I(s[0] == '-' ? -v : v);
}

// jet:op double_of_string
static microjet__val microjet__op_double_of_string(microjet__vm* vm, const microjet__val* str) {
    /* [+-]? (digits [. digits?] | . digits) ([eE] [+-]? digits)? */
    const char* s = MICROJET__SDATA(str);
    size_t n = MICROJET__SLEN(str), i = 0, start;
    int mantissa = 0, ok, shown = (int)(n > 64 ? 64 : n);
    char buf[64];
    char* text = buf;
    double v;
    if (i < n && (s[i] == '+' || s[i] == '-')) ++i;
    for (start = i; i < n && s[i] >= '0' && s[i] <= '9'; ++i) {}
    mantissa = i > start;
    if (i < n && s[i] == '.') {
        for (start = ++i; i < n && s[i] >= '0' && s[i] <= '9'; ++i) {}
        mantissa = mantissa || i > start;
    }
    ok = mantissa;
    if (ok && i < n && (s[i] == 'e' || s[i] == 'E')) {
        ++i;
        if (i < n && (s[i] == '+' || s[i] == '-')) ++i;
        for (start = i; i < n && s[i] >= '0' && s[i] <= '9'; ++i) {}
        ok = i > start;
    }
    if (!ok || i != n) return microjet__failf(vm, "double: '%.*s' is not a number", shown, s);
    if (n >= sizeof buf) { /* strtod needs a terminator, so a long number is copied to the arena */
        microjet__val* copy = microjet__str_new(vm, n + 1);
        if (!copy) return MICROJET__I(0);
        text = (char*)(copy + 1);
    }
    memcpy(text, s, n);
    text[n] = '\0';
    v = strtod(text[0] == '+' ? text + 1 : text, NULL);
    if (!isfinite(v)) return microjet__failf(vm, "double: '%.*s' is out of range", shown, s);
    return MICROJET__D(v);
}

// jet:op string_of_bool
static microjet__val microjet__op_string_of_bool(microjet__vm* vm, int b) { return microjet__str(vm, b ? "true" : "false", b ? 4 : 5); }
// jet:op string_of_int
static microjet__val microjet__op_string_of_int(microjet__vm* vm, int64_t i) {
    char buf[21];
    size_t n = microjet__i64(i, buf);
    return microjet__str(vm, buf, n);
}

#if MICROJET_DOUBLES && MICROJET_STRINGS
/* Shortest round-trip digits of d, formatted like JavaScript's Number#toString. */
/* `out` has room for 32 bytes: a sign, 17 digits, a point and a five-character exponent. */
static size_t microjet__format_double(double d, char* out) {
    char sci[40], digits[24];
    int prec, k = 0, n, i;
    size_t o = 0;
    const char* e;
    if (d == 0) {
        out[0] = '0';
        return 1;
    }
    for (prec = 1; prec <= 17; ++prec) {
        snprintf(sci, sizeof sci, "%.*e", prec - 1, d);
        if (strtod(sci, NULL) == d) break;
    }
    if (d < 0) out[o++] = '-';
    e = strchr(sci, 'e');
    for (i = d < 0 ? 1 : 0; sci + i < e; ++i)
        if (sci[i] != '.') digits[k++] = sci[i];
    while (k > 1 && digits[k - 1] == '0') --k;
    n = atoi(e + 1) + 1; /* value = 0.digits * 10^n */
    if (k <= n && n <= 21) {
        memcpy(out + o, digits, (size_t)k);
        o += (size_t)k;
        for (i = k; i < n; ++i) out[o++] = '0';
    } else if (0 < n && n <= 21) {
        memcpy(out + o, digits, (size_t)n);
        o += (size_t)n;
        out[o++] = '.';
        memcpy(out + o, digits + n, (size_t)(k - n));
        o += (size_t)(k - n);
    } else if (-6 < n && n <= 0) {
        out[o++] = '0';
        out[o++] = '.';
        for (i = 0; i < -n; ++i) out[o++] = '0';
        memcpy(out + o, digits, (size_t)k);
        o += (size_t)k;
    } else {
        out[o++] = digits[0];
        if (k > 1) {
            out[o++] = '.';
            memcpy(out + o, digits + 1, (size_t)(k - 1));
            o += (size_t)(k - 1);
        }
        o += (size_t)snprintf(out + o, 32 - o, "e%c%d", n - 1 > 0 ? '+' : '-', n - 1 > 0 ? n - 1 : 1 - n);
    }
    return o;
}
#endif

// jet:op string_of_double
static microjet__val microjet__op_string_of_double(microjet__vm* vm, double d) {
    char buf[48];
    if (!isfinite(d)) return microjet__fail(vm, "string: cannot convert a non-finite double to string");
    return microjet__str(vm, buf, microjet__format_double(d, buf));
}
// jet:op string_of_string
static microjet__val microjet__op_string_of_string(microjet__vm* vm, const microjet__val* s) { (void)vm; return MICROJET__L(s); }
