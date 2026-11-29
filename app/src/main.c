
// Create one zbus channel for sensor data
// Publish simulated sensor samples every 100 ms
// Add one listener for fast display updates
// Add one subscriber for slower logging
#include <zephyr/kernel.h>
#include <zephyr/zbus/zbus.h>
#include <zephyr/logging/log.h>
#include <stdbool.h>

LOG_MODULE_REGISTER(homework, LOG_LEVEL_DBG);
#define SENSOR_MS 100
#define POLL_MS 10
#define EVENT_COUNT 10
#define STACK_SIZE 1024

static int total_processed;

typedef struct {
    int32_t temperature_mc;
    uint32_t timestamp_ms;
} sensor_data;

void display_cb(const struct zbus_channel *chan)
{
    const sensor_data *msg = zbus_chan_const_msg(chan);
    LOG_INF("listener  > tmp %d mc", msg->temperature_mc);
}
ZBUS_LISTENER_DEFINE(display_lis, display_cb);

ZBUS_SUBSCRIBER_DEFINE(logger_sub, 50);

ZBUS_CHAN_DEFINE(
    temp_channel,
    sensor_data,
    NULL, NULL,
    ZBUS_OBSERVERS(display_lis, logger_sub),
    ZBUS_MSG_INIT(.temperature_mc = 0)
);

static void sensor_handler(struct k_work *work)
{
    ARG_UNUSED(work);
    total_processed++;
    LOG_INF("[HANDLER] processed event %d  tick=%u",
            total_processed, k_uptime_get_32());
}


static void sensor_sim_fn(void *p1, void *p2, void *p3)
{
    int i = 0;

    for (;;) {
        k_msleep(SENSOR_MS);
        sensor_data data = { .temperature_mc = 24000 + i++, .timestamp_ms = k_uptime_get_32() };
        zbus_chan_pub(&temp_channel, &data, K_NO_WAIT);
    }

}

static void logger_slow(void *p1, void *p2, void *p3)
{
    const struct zbus_channel *chan;
    while (!zbus_sub_wait(&logger_sub, &chan, K_FOREVER)) {
        while (!zbus_sub_wait(&logger_sub, &chan, K_NO_WAIT)) {
            // drain everything in the queue, only care bout last message. 
        }
        sensor_data msg;
        zbus_chan_read(chan, &msg, K_MSEC(160));
        k_msleep(350);// add work on this thread to show that it only shows the latest on zbus
        LOG_INF(" logger slow Temp: %d mC (lag=%u ms)", msg.temperature_mc,
                k_uptime_get_32() - msg.timestamp_ms);
    }
}

K_THREAD_DEFINE(sensor_thread,  STACK_SIZE, sensor_sim_fn, NULL, NULL, NULL, 5, 0, 0);
K_THREAD_DEFINE(logger_thread,  STACK_SIZE, logger_slow, NULL, NULL, NULL, 5, 0, 0);


int main(void)
{

    return 0;
}

