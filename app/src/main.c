#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include<zephyr/task_wdt/task_wdt.h>
LOG_MODULE_REGISTER(demo, LOG_LEVEL_DBG);

#define STACK_SIZE     1024
#define QUEUE_DEPTH    6
#define PROD_PERIOD_MS 500
#define CONS_START_MS  100
#define CONS_STEP_MS   50

struct sensor_msg {
	uint32_t timestamp_ms;
	int32_t value;
	uint8_t seq;
};

K_MSGQ_DEFINE(sensor_q, sizeof(struct sensor_msg), QUEUE_DEPTH, 4);


static void my_callback(int channel_id, void *user_data)
{
	ARG_UNUSED(channel_id);
	ARG_UNUSED(user_data);

	LOG_ERR("watchdog fired, consumer thread stuck");
}

static void producer(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	uint8_t seq = 0;

	while (true) {
		struct sensor_msg msg = {
			.timestamp_ms = k_uptime_get_32(),
			.value = 100 + seq,
			.seq = seq++,
		};

		if (k_msgq_put(&sensor_q, &msg, K_NO_WAIT) == 0) {
			LOG_INF("[PROD] sent seq=%u val=%d q=%u/%d",
				msg.seq, msg.value,
				k_msgq_num_used_get(&sensor_q), QUEUE_DEPTH);
		} else {
			LOG_ERR("[PROD] queue full");
		}

		k_msleep(PROD_PERIOD_MS);
	}
}

static void consumer(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	task_wdt_init(NULL);
	int chan = task_wdt_add(1000,
				/* timeout ms */ my_callback,
				/* called if thread misses feed */
				(void *)k_current_get());
	while (true) {
		struct sensor_msg msg;
        // every second, make it 50 ms slower, eventualy should get watchdogged 
		uint32_t sleep_ms = CONS_START_MS + (k_uptime_get_32() / 1000) * 50;

		if (k_msgq_get(&sensor_q, &msg, K_FOREVER) == 0) {
			uint32_t latency = k_uptime_get_32() - msg.timestamp_ms;

			LOG_INF("[CONS] got seq=%u val=%d q=%u/%d latency=%ums sleep=%ums",
				msg.seq, msg.value,
				k_msgq_num_used_get(&sensor_q), QUEUE_DEPTH,
				latency, sleep_ms);
		}
        task_wdt_feed(chan);

		k_msleep(sleep_ms);
	}
}

static void health_check(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (true) {
		if (((double)k_msgq_num_used_get(&sensor_q) / (double)QUEUE_DEPTH) > 0.75) {
			LOG_WRN("queue almost full");
		}
		k_msleep(500);
	}
}
K_THREAD_DEFINE(prod_thread, STACK_SIZE, producer, NULL, NULL, NULL, 5, 0, 0);
K_THREAD_DEFINE(cons_thread, STACK_SIZE, consumer, NULL, NULL, NULL, 5, 0, 0);
K_THREAD_DEFINE(health_thread, STACK_SIZE, health_check, NULL, NULL, NULL, 5, 0, 0);

int main(void)
{

           
	return 0;
}
