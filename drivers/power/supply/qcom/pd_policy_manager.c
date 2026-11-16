
#define pr_fmt(fmt)	"[USBPD-PM]: %s: " fmt, __func__

#include <linux/slab.h>
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/string.h>
#include <linux/power_supply.h>
#include <linux/delay.h>
#include <linux/workqueue.h>
#include <linux/platform_device.h>
#include <linux/pm_wakeup.h>
#include <linux/of.h>
#include <linux/iio/iio.h>
#include <dt-bindings/iio/qti_power_supply_iio.h>
#include <linux/iio/consumer.h>
#include "pd_policy_manager.h"

#define PCA_PPS_CMD_RETRY_COUNT	2

#define PD_SRC_PDO_TYPE_FIXED       0
#define PD_SRC_PDO_TYPE_BATTERY     1
#define PD_SRC_PDO_TYPE_VARIABLE    2
#define PD_SRC_PDO_TYPE_AUGMENTED   3

enum {
    PM_ALGO_RET_OK,
    PM_ALGO_RET_THERM_FAULT,
    PM_ALGO_RET_OTHER_FAULT,
    PM_ALGO_RET_CHG_DISABLED,
    PM_ALGO_RET_TAPER_DONE,
};

static struct usbpd_pm *__pdpm;

static int fc2_taper_timer;

enum cp_iio_type {
	CP_MASTER,
	CP_SLAVE,
};

enum cp_iio_channels {
	CHARGE_PUMP_PRESENT,
	CHARGE_PUMP_CHARGING_ENABLED,
	CHARGE_PUMP_STATUS,
	CHARGE_PUMP_SC_BATTERY_PRESENT,
	CHARGE_PUMP_SC_VBUS_PRESENT,
	CHARGE_PUMP_SC_BATTERY_VOLTAGE,
	CHARGE_PUMP_SC_BATTERY_CURRENT,
	CHARGE_PUMP_SC_BATTERY_TEMPERATURE,
	CHARGE_PUMP_SC_BUS_VOLTAGE,
	CHARGE_PUMP_SC_BUS_CURRENT,
	CHARGE_PUMP_SC_BUS_TEMPERATURE,
	CHARGE_PUMP_SC_DIE_TEMPERATURE,
	CHARGE_PUMP_SC_ALARM_STATUS,
	CHARGE_PUMP_SC_FAULT_STATUS,
	CHARGE_PUMP_SC_VBUS_ERROR_STATUS,
	CHARGE_PUMP_LN_PRESENT,
	CHARGE_PUMP_LN_CHARGING_ENABLED,
	CHARGE_PUMP_LN_STATUS,
	CHARGE_PUMP_LN_BATTERY_PRESENT,
	CHARGE_PUMP_LN_VBUS_PRESENT,
	CHARGE_PUMP_LN_BATTERY_VOLTAGE,
	CHARGE_PUMP_LN_BATTERY_CURRENT,
	CHARGE_PUMP_LN_BATTERY_TEMPERATURE,
	CHARGE_PUMP_LN_BUS_VOLTAGE,
	CHARGE_PUMP_LN_BUS_CURRENT,
	CHARGE_PUMP_LN_BUS_TEMPERATURE,
	CHARGE_PUMP_LN_DIE_TEMPERATURE,
	CHARGE_PUMP_LN_ALARM_STATUS,
	CHARGE_PUMP_LN_FAULT_STATUS,
	CHARGE_PUMP_LN_VBUS_ERROR_STATUS,
};

static const char * const cp_iio_chan_name[] = {
	[CHARGE_PUMP_PRESENT] = "present",
	[CHARGE_PUMP_CHARGING_ENABLED] = "charging_enabled",
	[CHARGE_PUMP_STATUS] = "status",
	[CHARGE_PUMP_SC_BATTERY_PRESENT] = "sc_battery_present",
	[CHARGE_PUMP_SC_VBUS_PRESENT] = "sc_vbus_present",
	[CHARGE_PUMP_SC_BATTERY_VOLTAGE] = "sc_battery_voltage",
	[CHARGE_PUMP_SC_BATTERY_CURRENT] = "sc_battery_current",
	[CHARGE_PUMP_SC_BATTERY_TEMPERATURE] = "sc_battery_temperature",
	[CHARGE_PUMP_SC_BUS_VOLTAGE] = "sc_bus_voltage",
	[CHARGE_PUMP_SC_BUS_CURRENT] = "sc_bus_current",
	[CHARGE_PUMP_SC_BUS_TEMPERATURE] = "sc_bus_temperature",
	[CHARGE_PUMP_SC_DIE_TEMPERATURE] = "sc_die_temperature",
	[CHARGE_PUMP_SC_ALARM_STATUS] = "sc_alarm_status",
	[CHARGE_PUMP_SC_FAULT_STATUS] = "sc_fault_status",
	[CHARGE_PUMP_SC_VBUS_ERROR_STATUS] = "sc_vbus_error_status",
	[CHARGE_PUMP_LN_PRESENT] = "ln_present",
	[CHARGE_PUMP_LN_CHARGING_ENABLED] = "ln_charging_enabled",
	[CHARGE_PUMP_LN_STATUS] = "status",
	[CHARGE_PUMP_LN_BATTERY_PRESENT] = "ln_battery_present",
	[CHARGE_PUMP_LN_VBUS_PRESENT] = "ln_vbus_present",
	[CHARGE_PUMP_LN_BATTERY_VOLTAGE] = "ln_battery_voltage",
	[CHARGE_PUMP_LN_BATTERY_CURRENT] = "ln_battery_current",
	[CHARGE_PUMP_LN_BATTERY_TEMPERATURE] = "ln_battery_temperature",
	[CHARGE_PUMP_LN_BUS_VOLTAGE] = "ln_bus_voltage",
	[CHARGE_PUMP_LN_BUS_CURRENT] = "ln_bus_current",
	[CHARGE_PUMP_LN_BUS_TEMPERATURE] = "ln_bus_temperature",
	[CHARGE_PUMP_LN_DIE_TEMPERATURE] = "ln_die_temperature",
	[CHARGE_PUMP_LN_ALARM_STATUS] = "ln_alarm_status",
	[CHARGE_PUMP_LN_FAULT_STATUS] = "ln_fault_status",
	[CHARGE_PUMP_LN_VBUS_ERROR_STATUS] = "ln_vbus_error_status",
};

static const char * const cp_sec_iio_chan_name[] = {
	[CHARGE_PUMP_PRESENT] = "present_slave",
	[CHARGE_PUMP_CHARGING_ENABLED] = "charging_enabled_slave",
	[CHARGE_PUMP_STATUS] = "status_slave",
	[CHARGE_PUMP_SC_BATTERY_PRESENT] = "sc_battery_present_slave",
	[CHARGE_PUMP_SC_VBUS_PRESENT] = "sc_vbus_present_slave",
	[CHARGE_PUMP_SC_BATTERY_VOLTAGE] = "sc_battery_voltage_slave",
	[CHARGE_PUMP_SC_BATTERY_CURRENT] = "sc_battery_current_slave",
	[CHARGE_PUMP_SC_BATTERY_TEMPERATURE] = "sc_battery_temperature_slave",
	[CHARGE_PUMP_SC_BUS_VOLTAGE] = "sc_bus_voltage_slave",
	[CHARGE_PUMP_SC_BUS_CURRENT] = "sc_bus_current_slave",
	[CHARGE_PUMP_SC_BUS_TEMPERATURE] = "sc_bus_temperature_slave",
	[CHARGE_PUMP_SC_DIE_TEMPERATURE] = "sc_die_temperature_slave",
	[CHARGE_PUMP_SC_ALARM_STATUS] = "sc_alarm_status_slave",
    [CHARGE_PUMP_SC_FAULT_STATUS] = "sc_fault_status_slave",
	[CHARGE_PUMP_SC_VBUS_ERROR_STATUS] = "sc_vbus_error_status_slave",
	[CHARGE_PUMP_LN_PRESENT] = "ln_present_slave",
	[CHARGE_PUMP_LN_CHARGING_ENABLED] = "ln_charging_enabled_slave",
	[CHARGE_PUMP_LN_STATUS] = "ln_status_slave",
	[CHARGE_PUMP_LN_BATTERY_PRESENT] = "ln_battery_present_slave",
	[CHARGE_PUMP_LN_VBUS_PRESENT] = "ln_vbus_present_slave",
	[CHARGE_PUMP_LN_BATTERY_VOLTAGE] = "ln_battery_voltage_slave",
	[CHARGE_PUMP_LN_BATTERY_CURRENT] = "ln_battery_current_slave",
	[CHARGE_PUMP_LN_BATTERY_TEMPERATURE] = "ln_battery_temperature_slave",
	[CHARGE_PUMP_LN_BUS_VOLTAGE] = "ln_bus_voltage_slave",
	[CHARGE_PUMP_LN_BUS_CURRENT] = "ln_bus_current_slave",
	[CHARGE_PUMP_LN_BUS_TEMPERATURE] = "ln_bus_temperature_slave",
	[CHARGE_PUMP_LN_DIE_TEMPERATURE] = "ln_die_temperature_slave",
	[CHARGE_PUMP_LN_ALARM_STATUS] = "ln_alarm_status_slave",
    [CHARGE_PUMP_LN_FAULT_STATUS] = "ln_fault_status_slave",
	[CHARGE_PUMP_LN_VBUS_ERROR_STATUS] = "ln_vbus_error_status_slave",
};

static bool is_cp_chan_valid(struct usbpd_pm *chip,
		enum cp_iio_channels chan)
{
	int rc;

	if (IS_ERR(chip->cp_iio[chan]))
		return false;

	if (!chip->cp_iio[chan]) {
		chip->cp_iio[chan] = fwnode_iio_channel_get_by_name(chip->pumps,
					cp_iio_chan_name[chan]);
		if (IS_ERR(chip->cp_iio[chan])) {
			rc = PTR_ERR(chip->cp_iio[chan]);
			if (rc == -EPROBE_DEFER)
				chip->cp_iio[chan] = NULL;
			pr_err("Failed to get IIO channel %s, rc=%d\n",
				cp_iio_chan_name[chan], rc);
			return false;
		}
	}

	return true;
}

static bool is_cp_psy_chan_valid(struct usbpd_pm *chip,
		enum cp_iio_channels chan)
{
	int rc;

	if (IS_ERR(chip->cp_sec_iio[chan]))
		return false;

	if (!chip->cp_sec_iio[chan]) {
		chip->cp_sec_iio[chan] = fwnode_iio_channel_get_by_name(chip->pumps,
					cp_sec_iio_chan_name[chan]);
		if (IS_ERR(chip->cp_sec_iio[chan])) {
			rc = PTR_ERR(chip->cp_sec_iio[chan]);
			if (rc == -EPROBE_DEFER)
				chip->cp_sec_iio[chan] = NULL;
			pr_err("Failed to get IIO channel %s, rc=%d\n",
				cp_sec_iio_chan_name[chan], rc);
			return false;
		}
	}

	return true;
}

int usbpd_get_iio_channel(struct usbpd_pm *chg,
			enum cp_iio_type type, int channel, int *val)
{
	struct iio_channel *iio_chan_list;
	int rc;

	if(chg->shutdown_flag)
		return -ENODEV;

	switch (type) {
	case CP_MASTER:
		if (!chg->isln8000flg) {
			if (!is_cp_chan_valid(chg, channel))
				return -ENODEV;
			iio_chan_list = chg->cp_iio[channel];
		} else {
			if (!is_cp_chan_valid(chg, (channel + IIO_SECOND_CHANNEL_OFFSET)))
				return -ENODEV;
			iio_chan_list = chg->cp_iio[channel + IIO_SECOND_CHANNEL_OFFSET];
		}
		break;
	case CP_SLAVE:
		if (!chg->isln8000flg) {
			if (!is_cp_psy_chan_valid(chg, channel))
				return -ENODEV;
			iio_chan_list = chg->cp_sec_iio[channel];
		} else {
			if (!is_cp_psy_chan_valid(chg, (channel + IIO_SECOND_CHANNEL_OFFSET)))
				return -ENODEV;
			iio_chan_list = chg->cp_sec_iio[channel + IIO_SECOND_CHANNEL_OFFSET];
		}
		break;
	default:
		pr_err_ratelimited("iio_type %d is not supported\n", type);
		return -EINVAL;
	}

	rc = iio_read_channel_processed(iio_chan_list, val);

	return rc < 0 ? rc : 0;
}

int usbpd_set_iio_channel(struct usbpd_pm *chg,
			enum cp_iio_type type, int channel, int val)
{
	struct iio_channel *iio_chan_list;
	int rc;

	if(chg->shutdown_flag)
		return -ENODEV;

	switch (type) {
	case CP_MASTER:
		if (!chg->isln8000flg) {
			if (!is_cp_chan_valid(chg, channel))
				return -ENODEV;
			iio_chan_list = chg->cp_iio[channel];
		} else {
			if (!is_cp_chan_valid(chg, (channel + IIO_SECOND_CHANNEL_OFFSET)))
				return -ENODEV;
			iio_chan_list = chg->cp_iio[channel + IIO_SECOND_CHANNEL_OFFSET];
		}
		break;
	case CP_SLAVE:
		if (!chg->isln8000flg) {
			if (!is_cp_psy_chan_valid(chg, channel))
				return -ENODEV;
			iio_chan_list = chg->cp_sec_iio[channel];
		} else {
			if (!is_cp_psy_chan_valid(chg, (channel + IIO_SECOND_CHANNEL_OFFSET)))
				return -ENODEV;
			iio_chan_list = chg->cp_sec_iio[channel + IIO_SECOND_CHANNEL_OFFSET];
		}
		break;
	default:
		pr_err_ratelimited("iio_type %d is not supported\n", type);
		return -EINVAL;
	}

	rc = iio_write_channel_raw(iio_chan_list, val);

	return rc < 0 ? rc : 0;
}

/*******************************PD API******************************/
/* TCPM source power supply online states */
#define TCPM_PSY_OFFLINE		0
#define TCPM_PSY_FIXED_ONLINE		1
#define TCPM_PSY_PROG_ONLINE		2

static int usbpd_pps_get_prop(struct usbpd_pm *pdpm,
				enum power_supply_property psp, int *val)
{
	union power_supply_propval pval = {0,};
	int ret;

	if (!pdpm->pps_psy)
		return -ENODEV;

	ret = power_supply_get_property(pdpm->pps_psy, psp, &pval);
	if (!ret)
		*val = pval.intval;

	return ret;
}

static int usbpd_pps_set_prop(struct usbpd_pm *pdpm,
				enum power_supply_property psp, int val)
{
	union power_supply_propval pval = { .intval = val };

	if (!pdpm->pps_psy)
		return -ENODEV;

	return power_supply_set_property(pdpm->pps_psy, psp, &pval);
}

static inline int check_typec_attached_snk(struct usbpd_pm *pdpm)
{
    int online = TCPM_PSY_OFFLINE;

    if (usbpd_pps_get_prop(pdpm, POWER_SUPPLY_PROP_ONLINE, &online) ||
        online == TCPM_PSY_OFFLINE)
        return -EINVAL;
    return 0;
}

static int usbpd_pps_enable_charging(struct usbpd_pm *pdpm, bool en,
				   u32 mV, u32 mA)
{
    int ret, cnt = 0;

    if (check_typec_attached_snk(pdpm) < 0)
        return -EINVAL;
    pr_debug("en = %d, %dmV, %dmA\n", en, mV, mA);

    do {
        ret = usbpd_pps_set_prop(pdpm, POWER_SUPPLY_PROP_ONLINE,
                                 en ? TCPM_PSY_PROG_ONLINE : TCPM_PSY_FIXED_ONLINE);
        cnt++;
    } while (ret && cnt < PCA_PPS_CMD_RETRY_COUNT);

    if (ret)
        pr_err("fail(%d)\n", ret);

    return ret;
}

static int usbpd_update_apdo_data(struct usbpd_pm *pdpm)
{
	int ret, val1;

	ret = usbpd_pps_get_prop(pdpm, POWER_SUPPLY_PROP_VOLTAGE_MAX, &val1);
	if (ret)
		return ret;
	pdpm->apdo_max_volt = val1 / 1000;

	ret = usbpd_pps_get_prop(pdpm, POWER_SUPPLY_PROP_VOLTAGE_MIN, &val1);
	if (ret)
		return ret;
	pdpm->apdo_min_volt = val1 / 1000;

	ret = usbpd_pps_get_prop(pdpm, POWER_SUPPLY_PROP_CURRENT_MAX, &val1);
	if (ret)
		return ret;
	pdpm->apdo_max_curr = val1 / 1000;

	return 0;
}

static bool usbpd_get_pps_status(struct usbpd_pm *pdpm)
{
    int ret, online = TCPM_PSY_OFFLINE;

    if (check_typec_attached_snk(pdpm) < 0)
        return false;

    if (!pdpm->is_pps_en_unlock) {
        pr_debug("pps en is locked\n");
        return false;
    }

    /* TCPM selects the source APDO matching the requested voltage */
    ret = usbpd_pps_enable_charging(pdpm, true, 5000, 3000);
    if (ret)
        return false;

    ret = usbpd_pps_get_prop(pdpm, POWER_SUPPLY_PROP_ONLINE, &online);
    if (ret || online != TCPM_PSY_PROG_ONLINE)
        return false;

    ret = usbpd_update_apdo_data(pdpm);
    if (ret)
        return false;

    pr_info("apdo %d mv ~ %d mv, %d ma\n",
           pdpm->apdo_min_volt, pdpm->apdo_max_volt, pdpm->apdo_max_curr);

    return true;
}

static int usbpd_select_pdo(struct usbpd_pm *pdpm, u32 mV, u32 mA)
{
	int ret, cnt = 0;

	if (check_typec_attached_snk(pdpm) < 0)
		return -EINVAL;

	/* Never above 11 V nor 3 A nor the APDO current, see the table */
	mV = min_t(u32, mV, 11000);
	mA = min_t(u32, mA, min(3000, pdpm->apdo_max_curr));

	pr_debug("%dmV, %dmA\n", mV, mA);

	do {
		ret = usbpd_pps_set_prop(pdpm, POWER_SUPPLY_PROP_CURRENT_NOW,
					 mA * 1000);
		if (!ret)
			ret = usbpd_pps_set_prop(pdpm, POWER_SUPPLY_PROP_VOLTAGE_NOW,
						 mV * 1000);
		cnt++;
	} while (ret && cnt < PCA_PPS_CMD_RETRY_COUNT);

	if (ret) {
		pr_err("fail(%d)\n", ret);
	} else {
		/* the APDO may change with the requested voltage */
		ret = usbpd_update_apdo_data(pdpm);
	}

	return ret;
}

static void usbpd_update_pps_state(struct usbpd_pm *pdpm)
{
    int online = TCPM_PSY_OFFLINE;
    int usb_type = POWER_SUPPLY_USB_TYPE_UNKNOWN;

    usbpd_pps_get_prop(pdpm, POWER_SUPPLY_PROP_ONLINE, &online);
    usbpd_pps_get_prop(pdpm, POWER_SUPPLY_PROP_USB_TYPE, &usb_type);

    if (online == TCPM_PSY_OFFLINE) {
        if (pdpm->is_pps_en_unlock)
            pr_info("detached\n");
        pdpm->is_pps_en_unlock = false;
        pdpm->hrst_cnt = 0;
    } else if (usb_type == POWER_SUPPLY_USB_TYPE_PD_PPS) {
        if (!pdpm->is_pps_en_unlock && pdpm->hrst_cnt < 5) {
            pr_info("en unlock\n");
            pdpm->is_pps_en_unlock = true;
        }
    } else {
        pdpm->is_pps_en_unlock = false;
    }
}

/************************wt API***************************/
static struct power_supply *usbpd_get_psy(struct usbpd_pm *pdpm,
					  struct power_supply **psy,
					  const char *prop)
{
	struct power_supply *p;

	if (!*psy) {
		p = power_supply_get_by_phandle(pdpm->dev->of_node, prop);
		if (IS_ERR_OR_NULL(p))
			pr_err("%s power supply not found\n", prop);
		else
			*psy = p;
	}

	return *psy;
}

static int usbpd_get_psy_prop(struct usbpd_pm *pdpm, struct power_supply **psy,
			      const char *prop, enum power_supply_property psp,
			      int *val)
{
	union power_supply_propval pval = {0,};
	int ret;

	if (!usbpd_get_psy(pdpm, psy, prop))
		return -ENODEV;

	ret = power_supply_get_property(*psy, psp, &pval);
	if (!ret)
		*val = pval.intval;

	return ret;
}

#define usbpd_get_bms_prop(pdpm, psp, val) \
	usbpd_get_psy_prop(pdpm, &(pdpm)->bms_psy, "fuel-gauge", psp, val)
#define usbpd_get_main_prop(pdpm, psp, val) \
	usbpd_get_psy_prop(pdpm, &(pdpm)->sw_psy, "main-charger", psp, val)

static int usbpd_set_main_prop(struct usbpd_pm *pdpm,
			       enum power_supply_property psp, int val)
{
	union power_supply_propval pval = { .intval = val };

	if (!usbpd_get_psy(pdpm, &pdpm->sw_psy, "main-charger"))
		return -ENODEV;

	return power_supply_set_property(pdpm->sw_psy, psp, &pval);
}

static int usbpd_pm_enable_sw(struct usbpd_pm *pdpm, bool en)
{
	int ret;

	ret = usbpd_set_main_prop(pdpm, POWER_SUPPLY_PROP_ONLINE, en);
	if (ret < 0) {
		pr_err("%s hz fail(%d)\n", en ? "exit" : "enter", ret);
		return ret;
	}

	pdpm->sw.charge_enabled = en;
	pr_info("en = %d\n", en);

	return 0;
}

/*
 * Get ibus current of switching charger
 *
*/
/*
static int usbpd_pm_update_sw_status(struct usbpd_pm *pdpm)
{
	int ret, ibus;

	ret = charger_dev_get_adc(pdpm->sw_chg, PCA_ADCCHAN_IBUS, &ibus,
				   &ibus);
	if (ret < 0) {
		pr_err("get swchg ibus fail(%d)\n", ret);
		return ret;
	}
	pdpm->sw.ibus_curr = ibus / 1000;

	return ret;
}
*/
static void usbpd_check_tcpc(struct usbpd_pm *pdpm)
{
    struct power_supply *psy;

    if (!pdpm->pps_psy) {
        psy = power_supply_get_by_phandle(pdpm->dev->of_node, "tcpc");
        if (IS_ERR_OR_NULL(psy))
            pr_err("get tcpc power supply fail\n");
        else
            pdpm->pps_psy = psy;
    }
}

/*
static void usbpd_check_pca_chg_swchg(struct usbpd_pm *pdpm)
{
	if (!pdpm->sw_chg) {
		pdpm->sw_chg = get_charger_by_name("primary_chg");
		if (!pdpm->sw_chg) {
			pr_err("get primary_chg fail\n");
		}
	}
}
*/

static int usbpd_pm_check_sw_enabled(struct usbpd_pm *pdpm)
{
	int ret, online;

	ret = usbpd_get_main_prop(pdpm, POWER_SUPPLY_PROP_ONLINE, &online);
	if (!ret)
		pdpm->sw.charge_enabled = !!online;

	return ret;
}

/*
 * veux charge policy.
 *
 * Both pumps are 2:1 dividers in parallel: Ibat ~= 2 x (Ibus master + Ibus
 * slave) and Vbus ~= 2 x Vbat.  Hard limits of this policy, applied whatever
 * the charger advertises:
 *
 * - PPS request: <= 11 V and <= min(3 A, APDO current).  TCPM does not run
 *   the cable discovery (no SOP' Discover Identity), so a 5 A e-marked cable
 *   can never be positively detected: 3 A is what any USB-C cable carries.
 * - Bus current: <= 3 A per pump, the pumps bus OCP is 3.75 A (DT).  Above
 *   3.3 A on one pump the policy stops.
 * - Battery current: <= 2 x PPS current x 95 % and never more than 10 A,
 *   ramped up by 500 mA per step from 1 A, and capped by the table below,
 *   the battery temperature and the thermal level (charge_control_limit).
 * - Battery voltage (gauge): CC to CV handover at 4.44 V (4.40 V below 15 C),
 *   the pumps stop at 4.472 V (stock float voltage) whatever happens, or when
 *   the pump itself reads 4.55 V (its battery OVP is 4.575 V).  Gauge and
 *   pump readings must agree within 200 mV plus 50 mOhm of path drop.
 * - Battery temperature, stock JEITA thresholds: pumps from 10 C to 48 C,
 *   only started below 45 C, 3 A below 15 C and above 45 C.
 * - Any read error, missing pump, pump fault, unexpected reading or PPS
 *   failure: pumps off, back to the fixed 5 V contract and the switching
 *   charger, and no new attempt until the charger is unplugged.
 */
#define FC_PPS_VOLT_MAX_MV		11000
#define FC_PPS_CURR_MAX_MA		3000
#define FC_PPS_CURR_START_MA		1500
#define FC_PPS_CURR_STEP_MA		250
#define FC_APDO_VOLT_MIN_MV		11000
#define FC_APDO_CURR_MIN_MA		2000
#define FC_IBUS_PUMP_MAX_MA		3000
#define FC_IBUS_PUMP_TRIP_MA		3300
#define FC_IBUS_SEC_STOP_MA		750
#define FC_IBAT_CEIL_MA			10000
#define FC_IBAT_START_MA		1000
#define FC_IBAT_RAMP_MA			500
#define FC_IBAT_TAPER_MA		2000
#define FC_IBAT_TRIP_MARGIN_MA		1000
#define FC_IBAT_COOL_WARM_MA		3000
#define FC_VBAT_MIN_MV			3500
#define FC_VBAT_CV_MV			4440
#define FC_VBAT_CV_COLD_MV		4400
#define FC_VBAT_MAX_MV			4472
#define FC_VBAT_CP_MAX_MV		4550
#define FC_VBAT_MISMATCH_MV		200
#define FC_VBAT_PATH_MOHM		50
#define FC_VBUS_STEP_MV			20
#define FC_VBUS_INIT_UP_MV		400
#define FC_VBUS_TRIP_MARGIN_MV		500
#define FC_TEMP_MIN			100	/* 0.1 C */
#define FC_TEMP_COOL			150
#define FC_TEMP_WARM			450
#define FC_TEMP_MAX			480
#define FC_SOC_MAX			98
#define FC_KEEPALIVE_MS			5000
#define FC_LOOP_MS			500
#define FC_IDLE_LOOP_MS			5000
#define FC_TAPER_LOOPS			(5000 / FC_LOOP_MS)
#define FC_TUNE_RETRIES			30
#define FC_ENABLE_RETRIES		3
#define FC_MAX_ATTEMPTS			3

static const struct {
	int vbat_mv;
	int ibat_ma;
} fc_vbat_table[] = {
	{ 4150, 10000 },
	{ 4250,  8000 },
	{ 4350,  6000 },
	{ 4400,  4500 },
	{ INT_MAX, 3000 },
};

/* charge_control_limit levels: battery current cap, last one = pumps off */
static const int fc_therm_ibat_ma[] = {
	10000, 8000, 6000, 5000, 4000, 3000, 2000, 0,
};

static bool fc_enable;
static bool fc_debug;
module_param_named(debug, fc_debug, bool, 0644);
MODULE_PARM_DESC(debug, "Log every policy loop");

#define fc_dbg(fmt, ...)						\
do {									\
	if (fc_debug)							\
		pr_info(fmt, ##__VA_ARGS__);				\
	else								\
		pr_debug(fmt, ##__VA_ARGS__);				\
} while (0)

static int usbpd_pm_read(struct usbpd_pm *pdpm, enum cp_iio_type type,
			 int chan, int *val, int *err)
{
	int ret = usbpd_get_iio_channel(pdpm, type, chan, val);

	if (ret)
		*err = ret;

	return ret;
}

static void usbpd_pm_decode_alarm(struct cp_device *cp, int val)
{
	cp->bat_ovp_alarm = !!(val & BAT_OVP_ALARM_MASK);
	cp->bat_ocp_alarm = !!(val & BAT_OCP_ALARM_MASK);
	cp->bus_ovp_alarm = !!(val & BUS_OVP_ALARM_MASK);
	cp->bus_ocp_alarm = !!(val & BUS_OCP_ALARM_MASK);
	cp->bat_ucp_alarm = !!(val & BAT_UCP_ALARM_MASK);
	cp->bat_therm_alarm = !!(val & BAT_THERM_ALARM_MASK);
	cp->bus_therm_alarm = !!(val & BUS_THERM_ALARM_MASK);
	cp->die_therm_alarm = !!(val & DIE_THERM_ALARM_MASK);
}

static void usbpd_pm_decode_fault(struct cp_device *cp, int val)
{
	cp->bat_ovp_fault = !!(val & BAT_OVP_FAULT_MASK);
	cp->bat_ocp_fault = !!(val & BAT_OCP_FAULT_MASK);
	cp->bus_ovp_fault = !!(val & BUS_OVP_FAULT_MASK);
	cp->bus_ocp_fault = !!(val & BUS_OCP_FAULT_MASK);
	cp->bat_therm_fault = !!(val & BAT_THERM_FAULT_MASK);
	cp->bus_therm_fault = !!(val & BUS_THERM_FAULT_MASK);
	cp->die_therm_fault = !!(val & DIE_THERM_FAULT_MASK);
}

static bool usbpd_pm_cp_fault(struct cp_device *cp)
{
	return cp->bat_ovp_fault || cp->bat_ocp_fault || cp->bus_ovp_fault ||
	       cp->bus_ocp_fault || cp->bat_therm_fault ||
	       cp->bus_therm_fault || cp->die_therm_fault;
}

static bool usbpd_pm_cp_alarm(struct cp_device *cp)
{
	return cp->bat_ocp_alarm || cp->bus_ocp_alarm || cp->bus_ovp_alarm ||
	       cp->die_therm_alarm;
}

static int usbpd_pm_update_cp_status(struct usbpd_pm *pdpm)
{
	int err = 0, val;

	if (!usbpd_pm_read(pdpm, CP_MASTER, CHARGE_PUMP_SC_BATTERY_VOLTAGE,
			   &val, &err))
		pdpm->cp.vbat_cp = val;
	if (!usbpd_pm_read(pdpm, CP_MASTER, CHARGE_PUMP_SC_BUS_VOLTAGE,
			   &val, &err))
		pdpm->cp.vbus_volt = val;
	if (!usbpd_pm_read(pdpm, CP_MASTER, CHARGE_PUMP_SC_BUS_CURRENT,
			   &val, &err))
		pdpm->cp.ibus_curr = val;
	if (!usbpd_pm_read(pdpm, CP_MASTER, CHARGE_PUMP_SC_VBUS_ERROR_STATUS,
			   &val, &err)) {
		pdpm->cp.vbus_error_low = !pdpm->isln8000flg &&
					  ((val >> 5) & 0x01);
		pdpm->cp.vbus_error_high = !pdpm->isln8000flg &&
					   ((val >> 4) & 0x01);
	}
	if (!usbpd_pm_read(pdpm, CP_MASTER, CHARGE_PUMP_CHARGING_ENABLED,
			   &val, &err))
		pdpm->cp.charge_enabled = !!val;
	if (!usbpd_pm_read(pdpm, CP_MASTER, CHARGE_PUMP_SC_ALARM_STATUS,
			   &val, &err))
		usbpd_pm_decode_alarm(&pdpm->cp, val);
	if (!usbpd_pm_read(pdpm, CP_MASTER, CHARGE_PUMP_SC_FAULT_STATUS,
			   &val, &err))
		usbpd_pm_decode_fault(&pdpm->cp, val);

	return err;
}

static int usbpd_pm_update_cp_sec_status(struct usbpd_pm *pdpm)
{
	int err = 0, val;

	if (!usbpd_pm_read(pdpm, CP_SLAVE, CHARGE_PUMP_SC_BUS_CURRENT,
			   &val, &err))
		pdpm->cp_sec.ibus_curr = val;
	if (!usbpd_pm_read(pdpm, CP_SLAVE, CHARGE_PUMP_CHARGING_ENABLED,
			   &val, &err))
		pdpm->cp_sec.charge_enabled = !!val;
	if (!usbpd_pm_read(pdpm, CP_SLAVE, CHARGE_PUMP_SC_ALARM_STATUS,
			   &val, &err))
		usbpd_pm_decode_alarm(&pdpm->cp_sec, val);
	if (!usbpd_pm_read(pdpm, CP_SLAVE, CHARGE_PUMP_SC_FAULT_STATUS,
			   &val, &err))
		usbpd_pm_decode_fault(&pdpm->cp_sec, val);

	return err;
}

static int usbpd_pm_enable_cp(struct usbpd_pm *pdpm, bool enable)
{
	return usbpd_set_iio_channel(pdpm, CP_MASTER,
				     CHARGE_PUMP_CHARGING_ENABLED, enable);
}

static int usbpd_pm_enable_cp_sec(struct usbpd_pm *pdpm, bool enable)
{
	return usbpd_set_iio_channel(pdpm, CP_SLAVE,
				     CHARGE_PUMP_CHARGING_ENABLED, enable);
}

static int usbpd_pm_check_cp_enabled(struct usbpd_pm *pdpm)
{
	int ret, val1;

	ret = usbpd_get_iio_channel(pdpm, CP_MASTER,
				    CHARGE_PUMP_CHARGING_ENABLED, &val1);
	if (!ret)
		pdpm->cp.charge_enabled = !!val1;

	return ret;
}

static int usbpd_pm_check_cp_sec_enabled(struct usbpd_pm *pdpm)
{
	int ret, val1;

	ret = usbpd_get_iio_channel(pdpm, CP_SLAVE,
				    CHARGE_PUMP_CHARGING_ENABLED, &val1);
	if (!ret)
		pdpm->cp_sec.charge_enabled = !!val1;

	return ret;
}

static int usbpd_update_bms(struct usbpd_pm *pdpm)
{
	int ret, val1;

	ret = usbpd_get_bms_prop(pdpm, POWER_SUPPLY_PROP_PRESENT, &val1);
	if (ret)
		return ret;
	if (!val1)
		return -ENODEV;

	ret = usbpd_get_bms_prop(pdpm, POWER_SUPPLY_PROP_CURRENT_NOW, &val1);
	if (ret)
		return ret;
	pdpm->cp.ibat_curr = val1 / 1000;

	ret = usbpd_get_bms_prop(pdpm, POWER_SUPPLY_PROP_VOLTAGE_NOW, &val1);
	if (ret)
		return ret;
	pdpm->cp.vbat_volt = val1 / 1000;

	ret = usbpd_get_bms_prop(pdpm, POWER_SUPPLY_PROP_TEMP, &val1);
	if (ret)
		return ret;
	pdpm->cp.batt_temp = val1;

	ret = usbpd_get_bms_prop(pdpm, POWER_SUPPLY_PROP_CAPACITY, &val1);
	if (ret)
		return ret;
	pdpm->soc = val1;

	return 0;
}

static int usbpd_pm_pps_curr_cap(struct usbpd_pm *pdpm)
{
	return min(FC_PPS_CURR_MAX_MA, pdpm->apdo_max_curr);
}

static int usbpd_pm_pps_volt_cap(struct usbpd_pm *pdpm)
{
	return min(FC_PPS_VOLT_MAX_MV, pdpm->apdo_max_volt);
}

/* Battery current the policy may ask for right now */
static int usbpd_pm_ibat_limit(struct usbpd_pm *pdpm)
{
	int vbat = pdpm->cp.vbat_volt;
	int temp = pdpm->cp.batt_temp;
	int lim, i;

	if (!fc_enable || temp < FC_TEMP_MIN || temp >= FC_TEMP_MAX)
		return 0;

	for (i = 0; i < ARRAY_SIZE(fc_vbat_table); i++)
		if (vbat < fc_vbat_table[i].vbat_mv)
			break;
	lim = fc_vbat_table[min_t(int, i, ARRAY_SIZE(fc_vbat_table) - 1)].ibat_ma;

	if (temp < FC_TEMP_COOL || temp >= FC_TEMP_WARM)
		lim = min(lim, FC_IBAT_COOL_WARM_MA);

	lim = min(lim, fc_therm_ibat_ma[pdpm->therm_level]);
	lim = min(lim, usbpd_pm_pps_curr_cap(pdpm) * 2 * 95 / 100);

	return min(lim, FC_IBAT_CEIL_MA);
}

static int usbpd_pm_request(struct usbpd_pm *pdpm, bool force)
{
	int ret;

	pdpm->request_voltage = clamp(pdpm->request_voltage,
				      pdpm->apdo_min_volt,
				      usbpd_pm_pps_volt_cap(pdpm));
	pdpm->request_current = min(pdpm->request_current,
				    usbpd_pm_pps_curr_cap(pdpm));

	if (!force && pdpm->request_voltage == pdpm->request_voltage_old &&
	    pdpm->request_current == pdpm->request_current_old &&
	    time_before(jiffies, pdpm->last_request +
				 msecs_to_jiffies(FC_KEEPALIVE_MS)))
		return 0;

	ret = usbpd_select_pdo(pdpm, pdpm->request_voltage,
			       pdpm->request_current);
	if (ret)
		return ret;

	pdpm->request_voltage_old = pdpm->request_voltage;
	pdpm->request_current_old = pdpm->request_current;
	pdpm->last_request = jiffies;

	return 0;
}

#define TAPER_TIMEOUT	FC_TAPER_LOOPS
static int usbpd_pm_fc2_charge_algo(struct usbpd_pm *pdpm)
{
	int vbat = pdpm->cp.vbat_volt;
	int vbat_drop = FC_VBAT_MISMATCH_MV +
			max(pdpm->cp.ibat_curr, 0) * FC_VBAT_PATH_MOHM / 1000;
	int ibat_trip = min(FC_IBAT_CEIL_MA, usbpd_pm_pps_curr_cap(pdpm) * 2) +
			FC_IBAT_TRIP_MARGIN_MA;
	int vbat_cv, ibat_lim, ibus_total, steps;
	int pps_online = TCPM_PSY_OFFLINE;

	usbpd_pps_get_prop(pdpm, POWER_SUPPLY_PROP_ONLINE, &pps_online);
	if (pps_online != TCPM_PSY_PROG_ONLINE) {
		pr_notice("PPS contract lost\n");
		return PM_ALGO_RET_OTHER_FAULT;
	}

	if (usbpd_pm_cp_fault(&pdpm->cp) || usbpd_pm_cp_fault(&pdpm->cp_sec)) {
		pr_notice("pump fault\n");
		return PM_ALGO_RET_OTHER_FAULT;
	}

	if (!pdpm->cp.charge_enabled ||
	    (!pdpm->cp_sec.charge_enabled && !pdpm->cp_sec_stopped)) {
		pr_notice("pump stopped: master %d slave %d\n",
			  pdpm->cp.charge_enabled, pdpm->cp_sec.charge_enabled);
		return PM_ALGO_RET_CHG_DISABLED;
	}

	if (abs(pdpm->cp.vbat_volt - pdpm->cp.vbat_cp) > vbat_drop) {
		pr_notice("vbat mismatch: gauge %d pump %d\n",
			  pdpm->cp.vbat_volt, pdpm->cp.vbat_cp);
		return PM_ALGO_RET_OTHER_FAULT;
	}

	if (pdpm->cp.ibus_curr > FC_IBUS_PUMP_TRIP_MA ||
	    pdpm->cp_sec.ibus_curr > FC_IBUS_PUMP_TRIP_MA ||
	    pdpm->cp.vbus_volt > FC_PPS_VOLT_MAX_MV + FC_VBUS_TRIP_MARGIN_MV ||
	    pdpm->cp.ibat_curr > ibat_trip) {
		pr_notice("out of range: vbus %d ibus %d/%d ibat %d\n",
			  pdpm->cp.vbus_volt, pdpm->cp.ibus_curr,
			  pdpm->cp_sec.ibus_curr, pdpm->cp.ibat_curr);
		return PM_ALGO_RET_OTHER_FAULT;
	}

	if (vbat >= FC_VBAT_MAX_MV || pdpm->cp.vbat_cp >= FC_VBAT_CP_MAX_MV) {
		pr_notice("vbat %d/%d reached the float voltage\n", vbat,
			  pdpm->cp.vbat_cp);
		return PM_ALGO_RET_TAPER_DONE;
	}

	ibat_lim = usbpd_pm_ibat_limit(pdpm);
	if (ibat_lim < FC_IBAT_TAPER_MA) {
		pr_notice("limited to %d mA, leaving\n", ibat_lim);
		return PM_ALGO_RET_THERM_FAULT;
	}

	vbat_cv = pdpm->cp.batt_temp < FC_TEMP_COOL ?
		  FC_VBAT_CV_COLD_MV : FC_VBAT_CV_MV;

	if (vbat > vbat_cv - 50 && pdpm->cp.ibat_curr < FC_IBAT_TAPER_MA) {
		if (fc2_taper_timer++ > TAPER_TIMEOUT) {
			pr_notice("charge pump taper charging done\n");
			fc2_taper_timer = 0;
			return PM_ALGO_RET_TAPER_DONE;
		}
	} else {
		fc2_taper_timer = 0;
	}

	/* ramp the target up, follow any decrease immediately */
	pdpm->ibat_target = min(ibat_lim, pdpm->ibat_target + FC_IBAT_RAMP_MA);

	/* battery current loop */
	if (pdpm->cp.ibat_curr > pdpm->ibat_target + 50)
		steps = -1;
	else if (pdpm->cp.ibat_curr > pdpm->ibat_target - 100)
		steps = 0;
	else
		steps = 1;

	/* battery voltage loop */
	if (vbat > vbat_cv)
		steps = -1;
	else if (vbat > vbat_cv - 7)
		steps = min(steps, 0);

	/* bus current loop: PPS request and per pump limit */
	ibus_total = pdpm->cp.ibus_curr + pdpm->cp_sec.ibus_curr;
	if (ibus_total > pdpm->request_current + 100 ||
	    pdpm->cp.ibus_curr > FC_IBUS_PUMP_MAX_MA ||
	    pdpm->cp_sec.ibus_curr > FC_IBUS_PUMP_MAX_MA)
		steps = -1;
	else if (ibus_total > pdpm->request_current - 50)
		steps = min(steps, 0);

	/* pump alarms: back off faster */
	if (usbpd_pm_cp_alarm(&pdpm->cp) || usbpd_pm_cp_alarm(&pdpm->cp_sec))
		steps = -5;

	pdpm->request_voltage += steps * FC_VBUS_STEP_MV;
	pdpm->request_current = min(pdpm->request_current + FC_PPS_CURR_STEP_MA,
				    usbpd_pm_pps_curr_cap(pdpm));

	fc_dbg("vbus %d ibus %d+%d vbat %d/%d ibat %d target %d lim %d temp %d steps %d req %dmV %dmA\n",
	       pdpm->cp.vbus_volt, pdpm->cp.ibus_curr, pdpm->cp_sec.ibus_curr,
	       pdpm->cp.vbat_volt, pdpm->cp.vbat_cp, pdpm->cp.ibat_curr,
	       pdpm->ibat_target, ibat_lim, pdpm->cp.batt_temp, steps,
	       pdpm->request_voltage, pdpm->request_current);

	return PM_ALGO_RET_OK;
}

static const unsigned char *pm_str[] = {
    "PD_PM_STATE_ENTRY",
    "PD_PM_STATE_FC2_ENTRY",
    "PD_PM_STATE_FC2_ENTRY_1",
    "PD_PM_STATE_FC2_ENTRY_2",
    "PD_PM_STATE_FC2_ENTRY_3",
    "PD_PM_STATE_FC2_TUNE",
    "PD_PM_STATE_FC2_EXIT",
};

static void usbpd_pm_move_state(struct usbpd_pm *pdpm, enum pm_state state)
{
	pr_info("state change:%s -> %s\n", pm_str[pdpm->state], pm_str[state]);
	pdpm->state = state;
	if (pdpm->fc_psy)
		power_supply_changed(pdpm->fc_psy);
}

/* pumps off, fixed PDO, switching charger back: today's 5 V path */
static void usbpd_pm_stop(struct usbpd_pm *pdpm)
{
	usbpd_pm_enable_cp_sec(pdpm, false);
	usbpd_pm_enable_cp(pdpm, false);
	usbpd_pm_check_cp_sec_enabled(pdpm);
	usbpd_pm_check_cp_enabled(pdpm);

	usbpd_pps_enable_charging(pdpm, false, 5000, 3000);

	usbpd_pm_enable_sw(pdpm, true);

	pdpm->request_voltage_old = 0;
	pdpm->request_current_old = 0;
	pdpm->cp_sec_stopped = false;
	pdpm->ibat_target = 0;
	if (pdpm->awake) {
		pm_relax(pdpm->dev);
		pdpm->awake = false;
	}
}

static bool usbpd_pm_can_start(struct usbpd_pm *pdpm)
{
	int vbat = pdpm->cp.vbat_volt;
	int vbat_cv = pdpm->cp.batt_temp < FC_TEMP_COOL ?
		      FC_VBAT_CV_COLD_MV : FC_VBAT_CV_MV;

	if (!fc_enable)
		return false;
	if (vbat < FC_VBAT_MIN_MV || vbat > vbat_cv - 100)
		return false;
	if (pdpm->cp.batt_temp < FC_TEMP_MIN || pdpm->cp.batt_temp >= FC_TEMP_WARM)
		return false;
	if (pdpm->soc >= FC_SOC_MAX)
		return false;

	return fc_therm_ibat_ma[pdpm->therm_level] >= FC_IBAT_TAPER_MA;
}

static int usbpd_pm_sm(struct usbpd_pm *pdpm)
{
	int ret;

	if (pdpm->state != PD_PM_STATE_ENTRY &&
	    pdpm->state != PD_PM_STATE_FC2_EXIT && pdpm->status_err) {
		pr_notice("status read failed (%d)\n", pdpm->status_err);
		pdpm->fault_latched = true;
		usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_EXIT);
	}

	switch (pdpm->state) {
	case PD_PM_STATE_ENTRY:
		if (pdpm->fault_latched || pdpm->attempts >= FC_MAX_ATTEMPTS)
			return 1;
		if (pdpm->status_err) {
			fc_dbg("status read failed (%d), waiting\n", pdpm->status_err);
			break;
		}
		if (pdpm->cp.charge_enabled || pdpm->cp_sec.charge_enabled) {
			pr_notice("pump on while idle, stopping it\n");
			usbpd_pm_stop(pdpm);
			break;
		}
		if (!usbpd_pm_can_start(pdpm)) {
			fc_dbg("waiting: vbat %d temp %d soc %d level %d\n",
			       pdpm->cp.vbat_volt, pdpm->cp.batt_temp, pdpm->soc,
			       pdpm->therm_level);
			break;
		}
		pdpm->attempts++;
		if (!pdpm->awake) {
			pm_stay_awake(pdpm->dev);
			pdpm->awake = true;
		}
		usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_ENTRY);
		break;

	case PD_PM_STATE_FC2_ENTRY:
		/* re-init both pumps, they come back disabled */
		ret = usbpd_set_iio_channel(pdpm, CP_MASTER, CHARGE_PUMP_PRESENT, true);
		if (!ret)
			ret = usbpd_set_iio_channel(pdpm, CP_SLAVE, CHARGE_PUMP_PRESENT, true);
		if (ret) {
			pr_notice("pump init failed (%d)\n", ret);
			pdpm->fault_latched = true;
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_EXIT);
			break;
		}
		usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_ENTRY_1);
		break;

	case PD_PM_STATE_FC2_ENTRY_1:
		if (!usbpd_get_pps_status(pdpm)) {
			pdpm->fault_latched = true;
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_EXIT);
			break;
		}
		pdpm->request_voltage = min(pdpm->cp.vbat_volt * 2 + FC_VBUS_INIT_UP_MV,
					    FC_PPS_VOLT_MAX_MV);
		pdpm->request_current = min(FC_PPS_CURR_START_MA,
					    usbpd_pm_pps_curr_cap(pdpm));
		/* not clamped to the APDO TCPM picked for 5 V: it may change */
		ret = usbpd_select_pdo(pdpm, pdpm->request_voltage,
				       pdpm->request_current);
		pdpm->request_voltage_old = pdpm->request_voltage;
		pdpm->request_current_old = pdpm->request_current;
		pdpm->last_request = jiffies;
		/* the APDO serving the request decides if the charger fits */
		if (ret || pdpm->apdo_max_volt < FC_APDO_VOLT_MIN_MV ||
		    pdpm->apdo_max_curr < FC_APDO_CURR_MIN_MA) {
			pr_notice("PPS not usable: ret %d apdo %d mV %d mA\n",
				  ret, pdpm->apdo_max_volt, pdpm->apdo_max_curr);
			pdpm->fault_latched = true;
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_EXIT);
			break;
		}
		pdpm->tune_retry = 0;
		usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_ENTRY_2);
		break;

	case PD_PM_STATE_FC2_ENTRY_2:
		if (pdpm->cp.vbus_error_low ||
		    pdpm->cp.vbus_volt < pdpm->cp.vbat_volt * 207 / 100) {
			pdpm->request_voltage += FC_VBUS_STEP_MV;
		} else if (pdpm->cp.vbus_error_high ||
			   pdpm->cp.vbus_volt > pdpm->cp.vbat_volt * 230 / 100) {
			pdpm->request_voltage -= FC_VBUS_STEP_MV;
		} else {
			pr_info("adapter volt tune ok, retry %d times\n",
				pdpm->tune_retry);
			pdpm->tune_retry = 0;
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_ENTRY_3);
			break;
		}
		if (++pdpm->tune_retry > FC_TUNE_RETRIES ||
		    usbpd_pm_request(pdpm, false)) {
			pr_notice("failed to tune adapter volt\n");
			pdpm->fault_latched = true;
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_EXIT);
		}
		break;

	case PD_PM_STATE_FC2_ENTRY_3:
		if (usbpd_pm_request(pdpm, false)) {
			pdpm->fault_latched = true;
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_EXIT);
			break;
		}
		/* the switching charger goes to HiZ, the pumps carry it all */
		if (usbpd_pm_enable_sw(pdpm, false)) {
			pdpm->fault_latched = true;
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_EXIT);
			break;
		}
		usbpd_pm_enable_cp(pdpm, true);
		usbpd_pm_enable_cp_sec(pdpm, true);
		usbpd_pm_check_cp_enabled(pdpm);
		usbpd_pm_check_cp_sec_enabled(pdpm);
		if (pdpm->cp.charge_enabled && pdpm->cp_sec.charge_enabled) {
			pdpm->ibat_target = FC_IBAT_START_MA;
			pdpm->cp_sec_stopped = false;
			fc2_taper_timer = 0;
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_TUNE);
		} else if (++pdpm->tune_retry > FC_ENABLE_RETRIES) {
			pr_notice("pumps did not start: master %d slave %d\n",
				  pdpm->cp.charge_enabled,
				  pdpm->cp_sec.charge_enabled);
			pdpm->fault_latched = true;
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_EXIT);
		}
		break;

	case PD_PM_STATE_FC2_TUNE:
		ret = usbpd_pm_fc2_charge_algo(pdpm);
		if (ret == PM_ALGO_RET_OTHER_FAULT || ret == PM_ALGO_RET_CHG_DISABLED) {
			pdpm->fault_latched = true;
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_EXIT);
			break;
		} else if (ret != PM_ALGO_RET_OK) {
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_EXIT);
			break;
		}

		if (usbpd_pm_request(pdpm, false)) {
			pdpm->fault_latched = true;
			usbpd_pm_move_state(pdpm, PD_PM_STATE_FC2_EXIT);
			break;
		}

		/* stop the second pump when either bus current is low in CV */
		if (pdpm->cp_sec.charge_enabled &&
		    pdpm->cp.vbat_volt > FC_VBAT_CV_COLD_MV - 50 &&
		    (pdpm->cp.ibus_curr < FC_IBUS_SEC_STOP_MA ||
		     pdpm->cp_sec.ibus_curr < FC_IBUS_SEC_STOP_MA)) {
			pr_info("second cp is disabled due to low ibus\n");
			usbpd_pm_enable_cp_sec(pdpm, false);
			usbpd_pm_check_cp_sec_enabled(pdpm);
			pdpm->cp_sec_stopped = true;
		}
		break;

	case PD_PM_STATE_FC2_EXIT:
		usbpd_pm_stop(pdpm);
		usbpd_pm_move_state(pdpm, PD_PM_STATE_ENTRY);
		if (pdpm->fault_latched)
			pr_notice("fast charging stopped until unplug\n");
		break;
	}

	return 0;
}

static void usbpd_pm_workfunc(struct work_struct *work)
{
	struct usbpd_pm *pdpm = container_of(work, struct usbpd_pm, pm_work.work);
	int err;

	if (!pdpm->pd_active)
		return;

	err = usbpd_update_bms(pdpm);
	if (!err)
		err = usbpd_pm_update_cp_status(pdpm);
	if (!err)
		err = usbpd_pm_update_cp_sec_status(pdpm);
	pdpm->status_err = err;

	if (usbpd_pm_sm(pdpm))
		return;

	queue_delayed_work(pdpm->wq, &pdpm->pm_work,
			   msecs_to_jiffies(pdpm->state == PD_PM_STATE_ENTRY ?
					    FC_IDLE_LOOP_MS : FC_LOOP_MS));
}

static void usbpd_pm_disconnect(struct usbpd_pm *pdpm)
{
	cancel_delayed_work(&pdpm->pm_work);
	usbpd_pm_stop(pdpm);

	pdpm->pps_supported = false;
	pdpm->fault_latched = false;
	pdpm->attempts = 0;
	usbpd_pm_move_state(pdpm, PD_PM_STATE_ENTRY);
}

static void usbpd_pd_contact(struct usbpd_pm *pdpm, bool connected)
{
	pdpm->pd_active = connected;
	pr_info("pd_active %d\n", pdpm->pd_active);
	if (connected) {
		usbpd_pm_check_sw_enabled(pdpm);
		queue_delayed_work(pdpm->wq, &pdpm->pm_work, 0);
	} else {
		usbpd_pm_disconnect(pdpm);
	}
}

/* Pick the pump variant fitted on this unit, both pumps must be there */
static bool usbpd_pm_check_pumps(struct usbpd_pm *pdpm)
{
	if (pdpm->pumps_ok)
		return true;

	if (is_cp_chan_valid(pdpm, 0) && is_cp_psy_chan_valid(pdpm, 0)) {
		pdpm->isln8000flg = false;
		pdpm->pumps_ok = true;
		pr_info("SC8551 charge pumps\n");
	} else if (is_cp_chan_valid(pdpm, IIO_SECOND_CHANNEL_OFFSET) &&
		   is_cp_psy_chan_valid(pdpm, IIO_SECOND_CHANNEL_OFFSET)) {
		pdpm->isln8000flg = true;
		pdpm->pumps_ok = true;
		pr_info("LN8000 charge pumps\n");
	}

	return pdpm->pumps_ok;
}

static void usb_psy_change_work(struct work_struct *work)
{
	struct usbpd_pm *pdpm = container_of(work,
				struct usbpd_pm, usb_psy_change_work);
	bool want;

	/*
	 * linux,skip-reset keeps EN_HIZ across a reboot: never leave the
	 * switching charger parked by a previous run.
	 */
	if (!pdpm->sw_checked && !pdpm->pd_active &&
	    !usbpd_pm_enable_sw(pdpm, true))
		pdpm->sw_checked = true;

	usbpd_check_tcpc(pdpm);
	if (!pdpm->pps_psy || !usbpd_pm_check_pumps(pdpm))
		return;

	usbpd_update_pps_state(pdpm);
	want = pdpm->is_pps_en_unlock && fc_enable;

	if (!pdpm->pd_active && want)
		usbpd_pd_contact(pdpm, true);
	else if (pdpm->pd_active && !want)
		usbpd_pd_contact(pdpm, false);
}

static int usbpd_psy_notifier_cb(struct notifier_block *nb,
			unsigned long event, void *data)
{
	struct usbpd_pm *pdpm = container_of(nb, struct usbpd_pm, nb);
	struct power_supply *psy = data;

	/* atomic notifier: everything else happens in the work */
	if (event != PSY_EVENT_PROP_CHANGED || pdpm->shutdown_flag)
		return NOTIFY_OK;

	if (pdpm->pps_psy && psy != pdpm->pps_psy)
		return NOTIFY_OK;

	queue_work(pdpm->wq, &pdpm->usb_psy_change_work);

	return NOTIFY_OK;
}

static int fc_enable_set(const char *val, const struct kernel_param *kp)
{
	int ret = param_set_bool(val, kp);

	if (!ret && __pdpm && __pdpm->wq)
		queue_work(__pdpm->wq, &__pdpm->usb_psy_change_work);

	return ret;
}

static const struct kernel_param_ops fc_enable_ops = {
	.set = fc_enable_set,
	.get = param_get_bool,
};
module_param_cb(enable, &fc_enable_ops, &fc_enable, 0644);
MODULE_PARM_DESC(enable, "Allow charge pump charging");

static enum power_supply_property usbpd_fc_props[] = {
	POWER_SUPPLY_PROP_ONLINE,
	POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT,
	POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT_MAX,
	POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT,
	POWER_SUPPLY_PROP_VOLTAGE_NOW,
	POWER_SUPPLY_PROP_CURRENT_NOW,
};

static int usbpd_fc_get_prop(struct power_supply *psy,
			     enum power_supply_property psp,
			     union power_supply_propval *val)
{
	struct usbpd_pm *pdpm = power_supply_get_drvdata(psy);

	switch (psp) {
	case POWER_SUPPLY_PROP_ONLINE:
		val->intval = pdpm->state == PD_PM_STATE_FC2_TUNE;
		break;
	case POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT:
		val->intval = pdpm->therm_level;
		break;
	case POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT_MAX:
		val->intval = ARRAY_SIZE(fc_therm_ibat_ma) - 1;
		break;
	case POWER_SUPPLY_PROP_CONSTANT_CHARGE_CURRENT:
		val->intval = pdpm->ibat_target * 1000;
		break;
	case POWER_SUPPLY_PROP_VOLTAGE_NOW:
		val->intval = pdpm->request_voltage_old * 1000;
		break;
	case POWER_SUPPLY_PROP_CURRENT_NOW:
		val->intval = pdpm->request_current_old * 1000;
		break;
	default:
		return -EINVAL;
	}

	return 0;
}

static int usbpd_fc_set_prop(struct power_supply *psy,
			     enum power_supply_property psp,
			     const union power_supply_propval *val)
{
	struct usbpd_pm *pdpm = power_supply_get_drvdata(psy);

	if (psp != POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT)
		return -EINVAL;

	if (val->intval < 0 || val->intval >= ARRAY_SIZE(fc_therm_ibat_ma))
		return -EINVAL;

	pdpm->therm_level = val->intval;

	return 0;
}

static int usbpd_fc_prop_writeable(struct power_supply *psy,
				   enum power_supply_property psp)
{
	return psp == POWER_SUPPLY_PROP_CHARGE_CONTROL_LIMIT;
}

static const struct power_supply_desc usbpd_fc_desc = {
	.name = "cp-manager",
	.type = POWER_SUPPLY_TYPE_UNKNOWN,
	.properties = usbpd_fc_props,
	.num_properties = ARRAY_SIZE(usbpd_fc_props),
	.get_property = usbpd_fc_get_prop,
	.set_property = usbpd_fc_set_prop,
	.property_is_writeable = usbpd_fc_prop_writeable,
};

static int  usbpd_iio_init(struct usbpd_pm *pdpm)
{
	pdpm->shutdown_flag = false;
	pdpm->isln8000flg = false;
	/*
	 * Only one pump variant is fitted: keep the channels in a child node
	 * so fw_devlink doesn't wait for the absent one.
	 */
	pdpm->pumps = device_get_named_child_node(pdpm->dev, "charge-pumps");
	if (!pdpm->pumps)
		return -ENODEV;
	pdpm->cp_iio = devm_kcalloc(pdpm->dev,
		ARRAY_SIZE(cp_iio_chan_name), sizeof(*pdpm->cp_iio), GFP_KERNEL);
	if (!pdpm->cp_iio)
		return -ENOMEM;
	pdpm->cp_sec_iio = devm_kcalloc(pdpm->dev,
		ARRAY_SIZE(cp_sec_iio_chan_name), sizeof(*pdpm->cp_sec_iio), GFP_KERNEL);
	if (!pdpm->cp_sec_iio)
		return -ENOMEM;
	return 0;
}

static int usbpd_pm_probe(struct platform_device *pdev)
{
	struct power_supply_config psy_cfg = {};
	struct usbpd_pm *pdpm;
	int ret;

	if (!pdev->dev.of_node)
		return -ENODEV;

	pdpm = devm_kzalloc(&pdev->dev, sizeof(struct usbpd_pm), GFP_KERNEL);
	if (!pdpm)
		return -ENOMEM;

	pdpm->dev = &pdev->dev;
	pdpm->pdev = pdev;
	platform_set_drvdata(pdev, pdpm);

	ret = usbpd_iio_init(pdpm);
	if (ret)
		return ret;

	pdpm->wq = alloc_ordered_workqueue("cp_manager", 0);
	if (!pdpm->wq)
		return -ENOMEM;

	INIT_WORK(&pdpm->usb_psy_change_work, usb_psy_change_work);
	INIT_DELAYED_WORK(&pdpm->pm_work, usbpd_pm_workfunc);
	device_init_wakeup(pdpm->dev, true);

	psy_cfg.drv_data = pdpm;
	psy_cfg.of_node = pdev->dev.of_node;
	pdpm->fc_psy = devm_power_supply_register(pdpm->dev, &usbpd_fc_desc,
						  &psy_cfg);
	if (IS_ERR(pdpm->fc_psy)) {
		ret = PTR_ERR(pdpm->fc_psy);
		destroy_workqueue(pdpm->wq);
		return ret;
	}

	__pdpm = pdpm;

	pdpm->nb.notifier_call = usbpd_psy_notifier_cb;
	power_supply_reg_notifier(&pdpm->nb);
	queue_work(pdpm->wq, &pdpm->usb_psy_change_work);

	return 0;
}

static void usbpd_pm_teardown(struct usbpd_pm *pdpm)
{
	power_supply_unreg_notifier(&pdpm->nb);
	cancel_work_sync(&pdpm->usb_psy_change_work);
	cancel_delayed_work_sync(&pdpm->pm_work);
	if (pdpm->pd_active)
		usbpd_pm_stop(pdpm);
	pdpm->pd_active = false;
	pdpm->shutdown_flag = true;
}

static int usbpd_pm_remove(struct platform_device *pdev)
{
	struct usbpd_pm *pdpm = platform_get_drvdata(pdev);

	usbpd_pm_teardown(pdpm);
	__pdpm = NULL;
	destroy_workqueue(pdpm->wq);
	if (pdpm->pps_psy)
		power_supply_put(pdpm->pps_psy);
	if (pdpm->sw_psy)
		power_supply_put(pdpm->sw_psy);
	if (pdpm->bms_psy)
		power_supply_put(pdpm->bms_psy);
	fwnode_handle_put(pdpm->pumps);

	return 0;
}

static void usbpd_pm_shutdown(struct platform_device *pdev)
{
	struct usbpd_pm *pdpm = platform_get_drvdata(pdev);

	if (pdpm)
		usbpd_pm_teardown(pdpm);
}

static const struct of_device_id usbpd_pm_dt_match[] = {
	{.compatible = "qcom,cp_manager"},
	{},
};

static struct platform_driver usbpd_pm_driver = {
	.driver = {
		.owner = THIS_MODULE,
		.name = "cp_manager",
		.of_match_table = usbpd_pm_dt_match,
	},
	.probe = usbpd_pm_probe,
	.remove = usbpd_pm_remove,
	.shutdown = usbpd_pm_shutdown,
};

static int __init usbpd_pm_init(void)
{
	return platform_driver_register(&usbpd_pm_driver);
};

static void __exit usbpd_pm_exit(void)
{
	platform_driver_unregister(&usbpd_pm_driver);
}

module_init(usbpd_pm_init);
module_exit(usbpd_pm_exit);
MODULE_LICENSE("GPL");
MODULE_AUTHOR("PPM");
MODULE_DESCRIPTION("pd_policy_manager");
MODULE_VERSION("1.0.0");