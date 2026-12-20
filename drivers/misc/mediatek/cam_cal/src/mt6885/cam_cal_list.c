/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2019 MediaTek Inc.
 */

#include <linux/kernel.h>
#include "cam_cal_list.h"
#include "eeprom_i2c_common_driver.h"
#include "eeprom_i2c_custom_driver.h"
#include "kd_imgsensor.h"

#define MAX_EEPROM_SIZE_16K 0x4000

extern unsigned int tsppk8a3288_gc08a3_read_region(struct i2c_client *client,
		unsigned int addr, unsigned char *data, unsigned int size);
extern unsigned int tsppk8f3287_gc08a3_read_region(struct i2c_client *client,
		unsigned int addr, unsigned char *data, unsigned int size);
extern unsigned int tsppkcf3290_gc13a0_read_region(struct i2c_client *client,
		unsigned int addr, unsigned char *data, unsigned int size);
extern unsigned int cxtvm18b10_gc08a3_read_region(struct i2c_client *client,
		unsigned int addr, unsigned char *data, unsigned int size);
extern unsigned int cxtvb18b09_gc08a3_read_region(struct i2c_client *client,
		unsigned int addr, unsigned char *data, unsigned int size);


struct stCAM_CAL_LIST_STRUCT g_camCalList[] = {
	{GC08A3_SENSOR_ID, 0xA0, tsppk8a3288_gc08a3_read_region},
	{GC08A3_SENSOR_ID + 1, 0xA0, tsppk8f3287_gc08a3_read_region},
	{GC13A0_SENSOR_ID, 0xA0, tsppkcf3290_gc13a0_read_region},
	{GC08A3_SENSOR_ID + 2, 0xA0, cxtvm18b10_gc08a3_read_region},
	{GC08A3_SENSOR_ID + 3, 0xA0, cxtvb18b09_gc08a3_read_region},
	/*Below is commom sensor */
	{IMX586_SENSOR_ID, 0xA0, Common_read_region, MAX_EEPROM_SIZE_16K,
		BL24SA64_write_region},
	{IMX576_SENSOR_ID, 0xA2, Common_read_region},
	{IMX519_SENSOR_ID, 0xA0, Common_read_region},
	{IMX319_SENSOR_ID, 0xA2, Common_read_region, MAX_EEPROM_SIZE_16K},
	{S5K3M5SX_SENSOR_ID, 0xA2, Common_read_region, MAX_EEPROM_SIZE_16K,
		BL24SA64_write_region},
	{IMX686_SENSOR_ID, 0xA0, Common_read_region, MAX_EEPROM_SIZE_16K},
	{HI846_SENSOR_ID, 0xA0, Common_read_region, MAX_EEPROM_SIZE_16K},
	{S5KGD1SP_SENSOR_ID, 0xA8, Common_read_region, MAX_EEPROM_SIZE_16K},
	{S5K2T7SP_SENSOR_ID, 0xA4, Common_read_region},
	{IMX386_SENSOR_ID, 0xA0, Common_read_region},
	{S5K2L7_SENSOR_ID, 0xA0, Common_read_region},
	{IMX398_SENSOR_ID, 0xA0, Common_read_region},
	{IMX350_SENSOR_ID, 0xA0, Common_read_region},
	{IMX386_MONO_SENSOR_ID, 0xA0, Common_read_region},
	{IMX499_SENSOR_ID, 0xA0, Common_read_region},
	{S5KJD1_SENSOR_ID, 0xB0, Common_read_region, DEFAULT_MAX_EEPROM_SIZE_8K,
		DW9763_write_region},
	{IMX481_SENSOR_ID, 0xA4, Common_read_region, DEFAULT_MAX_EEPROM_SIZE_8K,
		BL24SA64_write_region},
	{OV13B10LN_SENSOR_ID, 0xB0, Common_read_region},
#ifdef SUPPORT_S5K4H7
	{S5K4H7LN_SENSOR_ID, 0x20, s5k4h7_read_region},
#endif
	/*  ADD before this line */
	{0, 0, 0}       /*end of list */
};

unsigned int cam_cal_get_sensor_list(
	struct stCAM_CAL_LIST_STRUCT **ppCamcalList)
{
	if (ppCamcalList == NULL)
		return 1;

	*ppCamcalList = &g_camCalList[0];
	return 0;
}


