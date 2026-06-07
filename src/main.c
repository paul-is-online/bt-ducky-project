#include "zephyr/bluetooth/assigned_numbers.h"
#include "zephyr/logging/log_core.h"
#include "zephyr/sys/printk.h"
#include <stdint.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gap.h>
#include <zephyr/bluetooth/conn.h>
#include <zephyr/logging/log.h>
#include <dk_buttons_and_leds.h>
#include <zephyr/bluetooth/uuid.h>
#include <zephyr/bluetooth/addr.h>
#include <zephyr/settings/settings.h>
#include <bluetooth/services/lbs.h>
LOG_MODULE_REGISTER(application, LOG_LEVEL_DBG);

#define DEVICE_NAME         CONFIG_BT_DEVICE_NAME
#define DEVICE_NAME_LEN     (sizeof(DEVICE_NAME) - 1)
#define COMPANY_ID_CODE 0x0059

#define USER_BUTTON DK_BTN1_MSK
#define CONNECTION_STATUS_LED   DK_LED2

static unsigned char url_data[] = {0x17,'/','/','a','c','a','d','e','m','y','.',
                                 'n','o','r','d','i','c','s','e','m','i','.',
                                 'c','o','m'};

/* Manufacturer-specific stuff */
typedef struct adv_mfg_data_type {
    uint16_t company_code;
    uint16_t number_press;
};

static struct adv_mfg_data_type adv_mfg_data = {COMPANY_ID_CODE, 0x00};



struct bt_conn *my_conn = NULL;



/* --- Advertising data --- */
static const struct bt_data ad[] = {
	/* STEP 4.1.2 - Set the advertising flags, this is AD0 in the BT advertising packet */
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_NO_BREDR | BT_LE_AD_GENERAL)), /*AD type and AD data. The AD type is standardised by the SIG. Bitwise OR at the end so the value is both discoveable mode + no br/edr */

	/* STEP 4.1.3 - Set the advertising packet data  */
    BT_DATA(BT_DATA_NAME_COMPLETE, DEVICE_NAME, DEVICE_NAME_LEN),

    /* Custom manufacturer data */
    BT_DATA(BT_DATA_MANUFACTURER_DATA, (unsigned char *)&adv_mfg_data, sizeof(adv_mfg_data))

};

/* --- Scan response data --- */
static const struct bt_data sd[] = {
    /* 4.2.3 Include the URL data in the scan response packet*/
    //BT_DATA(BT_DATA_URI, url_data, sizeof(url_data)),

    /* Include the device UUID in the scan response */
    BT_DATA_BYTES(BT_DATA_UUID128_ALL, BT_UUID_128_ENCODE(0x00001523, 0x1212, 0xefde, 0x1523, 0x785feabcd123)),
};

/* Advertising params, i.e. connectibility */
static const struct bt_le_adv_param *adv_param = 
    BT_LE_ADV_PARAM((BT_LE_ADV_OPT_CONN|BT_LE_ADV_OPT_USE_IDENTITY), 800, 801, NULL);



/* Old public button counter. Non-connectable */
/*
static void button_changed(uint32_t button_state, uint32_t has_changed)
{
	if (has_changed & button_state & USER_BUTTON) {
		adv_mfg_data.number_press += 1;
		bt_le_adv_update_data(ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
	}
}
*/


/* Connectable button counter callback */
static void button_changed(uint32_t button_state, uint32_t has_changed) {
    int err;
    bool user_button_chagned = (has_changed & USER_BUTTON) ? true : false;
    bool user_button_pressed = (button_state & USER_BUTTON) ? true : false;
    if (user_button_chagned) {
        LOG_INF("Button %s", (user_button_pressed ? "pressed" : "released"));

        err = bt_lbs_send_button_state(user_button_pressed);
        if (err) {
            LOG_ERR("Couldn't send notification. (err: %d)", err);
        }
    }
}

static int init_button(void)
{
	int err;

	err = dk_buttons_init(button_changed);
	if (err) {
		printk("Cannot init buttons (err: %d)\n", err);
	}

	return err;
}




/* STEP 5.2 - Resume advertising after a disconnection */
static void adv_work_handler(struct k_work *work)
{
	int err = bt_le_adv_start(adv_param, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));

	if (err) {
		printk("Advertising failed to start (err %d)\n", err);
		return;
	}

	printk("Advertising successfully started\n");
}

K_WORK_DEFINE(adv_work, adv_work_handler);

static void advertising_start(void)
{
	k_work_submit(&adv_work);
}

static void recycled_cb(void)
{
	printk("Connection object available from previous conn. Disconnect is complete!\n");
	advertising_start();
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
	.recycled = recycled_cb,
};




/* Connection events! What happens when connected, when disconnected and when REALLY disconnected (on_recycled) */
void on_connected(struct bt_conn *conn, uint8_t err) {
    struct bt_conn_info info;
    err = bt_conn_get_info(conn, &info);
    if (err) {
        LOG_ERR("bt_conn_get_info returned %d", err);
        return;
    }

    if (err) {
        LOG_ERR("Connection error, %d", err);
    }
    LOG_INF("Connected");
    my_conn = bt_conn_ref(conn);
    int error_led;
    error_led = dk_set_led(CONNECTION_STATUS_LED, 1);
    if (error_led) {
        LOG_ERR("Cannot power on LED - error %d", error_led);
    }
    double connection_interval = BT_GAP_US_TO_CONN_INTERVAL(info.le.interval_us) *1.25; // in ms
    uint16_t supervision_timeout = info.le.timeout*10; // in ms
    LOG_INF("Connection parameters: interval %.2f ms, latency %d intervals, timeout %d ms", connection_interval, info.le.latency, supervision_timeout);
}

void on_disconnected(struct bt_conn *conn, uint8_t reason) {
    LOG_INF("Disconnected. Reason: %d", reason);
    bt_conn_unref(conn);
    dk_set_led(CONNECTION_STATUS_LED, 0);
}

void on_recycled(void) {
    advertising_start();
}

void on_le_param_updated(struct bt_conn *conn, uint16_t interval, uint16_t latency, uint16_t timeout)
{
    double connection_interval = interval*1.25;         // in ms
    uint16_t supervision_timeout = timeout*10;          // in ms
    LOG_INF("Connection parameters updated: interval %.2f ms, latency %d intervals, timeout %d ms", connection_interval, latency, supervision_timeout);
}

static struct bt_conn_cb connection_callbacks = {
    .connected              = on_connected,
    .disconnected           = on_disconnected,
    .recycled               = on_recycled,
    .le_param_updated       = on_le_param_updated,
};




int main(void)
{
    int err;

    err = dk_leds_init();
    if (err) {
        LOG_ERR("Failed to initialise LEDs (err: %d)", err);
        return -1;
    }

    err = init_button();
    if (err) {
        printk("Button init failed (err: %d)\n", err);
        return -1;
    }

    bt_addr_le_t addr;
    err = bt_addr_le_from_str("FF:EE:DD:CC:BB:AA", "random", &addr);
    if (err) {
        printk("Invalid BT address (err %d)\n", err);
    }

    err = bt_id_create(&addr, NULL);
    if (err < 0) {
        printk("Creating new BR ID failed (err %d)\n", err);
    }

    err = bt_enable(NULL);
    if (err) {
        LOG_ERR("Bluetooth init failed (err %d)\n", err);
        return -1;
    }
    LOG_INF("Bluetooth initialised\n");

    if (IS_ENABLED(CONFIG_BT_SETTINGS)) {
        settings_load();
    }

    /* Register callback on connection */
    err = bt_conn_cb_register(&connection_callbacks);
    if (err) {
        LOG_ERR("Connection callback failed to register (err %d)", err);
        return -1;
    }

    /* STEP 5.3 - Start connectable advertising */
	k_work_init(&adv_work, adv_work_handler);
	advertising_start();

    /*
    err = bt_le_adv_start(BT_LE_ADV_NCONN, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
    if (err) {
        LOG_ERR("Advertising failed to start (err %d)\n", err);
        return -1;
    }
    */
    return 0;
}