#include <zephyr/kernel.h>
#include <zephyr/drivers/sensor.h>
#include <microjet/microjet.h>
#include <string.h>

static const char limits_rule[] = {
#include "rules/limits.jet.json.inc"
};

/* The die temperature. On a board: sensor_channel_get(dev, SENSOR_CHAN_DIE_TEMP, &cpu_temp). */
static struct sensor_value cpu_temp = {42, 500000};

/* reading(sensor): the arguments arrive as a JSON array, the result goes back as JSON text. */
static int reading(void* user, const char* args, size_t len, char* result, size_t size) {
    static const char cpu[] = "[\"cpu_temp\"]";
    (void)user;
    if (len != sizeof cpu - 1 || memcmp(args, cpu, len) != 0) {
        snprintk(result, size, "no sensor %.*s", (int)len, args);
        return 1;   /* nonzero fails the evaluation, with result as the message */
    }
    snprintk(result, size, "%d.%06d", cpu_temp.val1, cpu_temp.val2);
    return 0;
}

/* Signatures are checked when the rule loads: a mismatch is a load error. */
static const microjet_function functions[] = {{"reading", "string -> double", reading, NULL}};

static unsigned char buf[2048];
static microjet_program prog;

int main(void) {
    microjet_problem problem;
    char out[64];

    if (microjet_load_json_with(&prog, limits_rule, sizeof limits_rule, functions, 1, buf, sizeof buf, &problem) != MICROJET_OK) {
        return -1;
    }

    if (microjet_evaluate_json(&prog, "{}", 2, out, sizeof out) == MICROJET_OK) printk("%s\n", out);
    /* {"alarm":false,"temp":42.5} */

    cpu_temp.val1 = 71;
    if (microjet_evaluate_json(&prog, "{}", 2, out, sizeof out) == MICROJET_OK) printk("%s\n", out);
    /* {"alarm":true,"temp":71.5} */
    return 0;
}
