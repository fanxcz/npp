/* Deterministic host peripheral model. Does not access real hardware. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <inttypes.h>

void npp_fw_run(void);
static uint64_t now_us, steps, limit, watchdog_at;
static bool modes[49], levels[49], attached[49], watchdog, input_set[49], input_level[49];
static uint64_t edges[49];

static void event(const char* kind, uint64_t pin, uint64_t value) {
    printf("{\"event\":\"%s\",\"us\":%" PRIu64 ",\"pin\":%" PRIu64 ",\"value\":%" PRIu64 "}\n",
           kind,
           now_us,
           pin,
           value);
}
static void tick(void) {
    if (++steps > limit) {
        event("step_limit", 0, limit);
        exit(0);
    }
}
uint64_t npp_hal_sdk_chip_info(uint64_t field) {
    tick();
    return field == 0 ? 9 : field == 1 ? 2 : field == 2 ? 2 : 0;
}
uint64_t npp_hal_sdk_micros(void) {
    tick();
    return now_us;
}
bool npp_hal_sdk_gpio_mode(uint64_t pin, bool output) {
    tick();
    if (pin >= 49)
        return false;
    modes[pin] = output;
    event("gpio_mode", pin, output);
    return true;
}
bool npp_hal_sdk_gpio_write(uint64_t pin, bool high) {
    tick();
    if (pin >= 49 || !modes[pin])
        return false;
    if (high && !levels[pin] && attached[pin] && edges[pin] != UINT64_MAX)
        ++edges[pin];
    levels[pin] = high;
    event("gpio_write", pin, high);
    return true;
}
uint64_t npp_hal_sdk_gpio_read(uint64_t pin) {
    tick();
    if (pin >= 49)
        return 2;
    uint64_t value = !modes[pin] && input_set[pin] ? input_level[pin] : levels[pin];
    event("gpio_read", pin, value);
    return value;
}
void npp_hal_sdk_sleep(uint64_t ms) {
    tick();
    if (ms > 60000 || now_us > UINT64_MAX - ms * 1000) {
        event("invalid_sleep", 0, ms);
        exit(2);
    }
    now_us += ms * 1000;
    event("sleep", 0, ms);
    if (watchdog && now_us - watchdog_at >= UINT64_C(5000000)) {
        event("watchdog_timeout", 0, now_us - watchdog_at);
        exit(2);
    }
}
uint64_t npp_hal_sdk_task_count(void) {
    tick();
    return 1;
}
bool npp_hal_sdk_irq_attach(uint64_t pin) {
    tick();
    if (pin >= 49 || attached[pin])
        return false;
    attached[pin] = true;
    edges[pin] = 0;
    return true;
}
bool npp_hal_sdk_irq_detach(uint64_t pin) {
    tick();
    if (pin >= 49 || !attached[pin])
        return false;
    attached[pin] = false;
    return true;
}
uint64_t npp_hal_sdk_irq_take(uint64_t pin) {
    tick();
    if (pin >= 49 || !attached[pin])
        return UINT64_MAX;
    uint64_t count = edges[pin];
    edges[pin] = 0;
    event("irq_count", pin, count);
    return count;
}
bool npp_hal_sdk_watchdog_add(void) {
    tick();
    if (watchdog)
        return false;
    watchdog = true;
    watchdog_at = now_us;
    return true;
}
bool npp_hal_sdk_watchdog_feed(void) {
    tick();
    if (!watchdog)
        return false;
    watchdog_at = now_us;
    return true;
}
bool npp_hal_sdk_watchdog_remove(void) {
    tick();
    if (!watchdog)
        return false;
    watchdog = false;
    return true;
}
int main(int argc, char** argv) {
    if (argc < 2 || argc > 51)
        return 2;
    limit = strtoull(argv[1], NULL, 10);
    if (!limit || limit > 10000)
        return 2;
    for (int i = 2; i < argc; ++i) {
        char* end;
        unsigned long pin = strtoul(argv[i], &end, 10);
        if (end == argv[i] || pin >= 49 || *end != '=' || (end[1] != '0' && end[1] != '1') ||
            end[2] || input_set[pin])
            return 2;
        input_set[pin] = true;
        input_level[pin] = end[1] == '1';
    }
    npp_fw_run();
    event("complete", 0, steps);
    return 0;
}
