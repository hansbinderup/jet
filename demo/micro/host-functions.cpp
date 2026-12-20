#include <zephyr/kernel.h>
#include <zephyr/drivers/sensor.h>
#include <microjet/microjet.hpp>

static const char limits_rule[] = {
#include "rules/limits.jet.json.inc"
};

// The die temperature. On a board: sensor_channel_get(dev, SENSOR_CHAN_DIE_TEMP, &cpu_temp).
static sensor_value cpu_temp = {42, 500000};

// reading(sensor): the arguments arrive as a JSON array, the result goes back as JSON text.
static int reading(void*, const char* args, std::size_t len, char* result, std::size_t size) {
    if (std::string_view(args, len) != R"(["cpu_temp"])") {
        snprintk(result, size, "no sensor %.*s", static_cast<int>(len), args);
        return 1;   // nonzero fails the evaluation, with result as the message
    }
    snprintk(result, size, "%d.%06d", cpu_temp.val1, cpu_temp.val2);
    return 0;
}

// Signatures are checked when the rule loads: a mismatch is a load error.
static const microjet::Function functions[] = {{"reading", "string -> double", reading, nullptr}};

static unsigned char buf[2048];

int main() {
    const auto rules = microjet::parse({limits_rule, sizeof limits_rule}, buf, functions, 1);
    if (!rules) return -1;

    char out[64];
    if (microjet::evaluate(rules, "{}", out) == MICROJET_OK) printk("%s\n", out);
    // {"alarm":false,"temp":42.5}

    cpu_temp.val1 = 71;
    if (microjet::evaluate(rules, "{}", out) == MICROJET_OK) printk("%s\n", out);
    // {"alarm":true,"temp":71.5}
    return 0;
}
