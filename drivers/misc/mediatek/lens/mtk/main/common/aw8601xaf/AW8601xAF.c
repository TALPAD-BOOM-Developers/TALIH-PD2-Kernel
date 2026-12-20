/*
 * Copyright (C) 2022 MediaTek Inc.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 2 as
 * published by the Free Software Foundation.
 *
 * AW8601xAF voice coil motor driver
 */

#include <linux/i2c.h>
#include <linux/delay.h>
#include <linux/uaccess.h>
#include <linux/fs.h>
#include <linux/slab.h>
#include <linux/spinlock.h>

#include "lens_info.h"
#include "AW8601xAF.h"

#define AF_I2C_SLAVE_ADDR 0x0C

static struct i2c_client *g_pstAF_I2Cclient;
static int *g_pAF_Opened;
static spinlock_t *g_pAF_SpinLock;
static unsigned long g_u4AF_INF;
static unsigned long g_u4AF_MACRO = 1023;
static unsigned long g_u4CurrPosition;
static unsigned char g_motor_type;

static int aw8601_send(const unsigned char *buf, int len)
{
	struct i2c_msg msg;

	if (!g_pstAF_I2Cclient || !g_pstAF_I2Cclient->adapter)
		return -EINVAL;

	g_pstAF_I2Cclient->addr = AF_I2C_SLAVE_ADDR;
	msg.addr = AF_I2C_SLAVE_ADDR;
	msg.flags = 0;
	msg.len = len;
	msg.buf = (unsigned char *)buf;

	if (i2c_transfer(g_pstAF_I2Cclient->adapter, &msg, 1) == 1)
		return 0;
	return -EAGAIN;
}

static int aw8601_read_reg(unsigned char reg, unsigned char *val)
{
	struct i2c_msg msgs[2];

	if (!g_pstAF_I2Cclient || !g_pstAF_I2Cclient->adapter)
		return -EINVAL;

	g_pstAF_I2Cclient->addr = AF_I2C_SLAVE_ADDR;
	msgs[0].addr = AF_I2C_SLAVE_ADDR;
	msgs[0].flags = 0;
	msgs[0].len = 1;
	msgs[0].buf = &reg;
	msgs[1].addr = AF_I2C_SLAVE_ADDR;
	msgs[1].flags = I2C_M_RD;
	msgs[1].len = 1;
	msgs[1].buf = val;

	if (i2c_transfer(g_pstAF_I2Cclient->adapter, msgs, 2) == 2)
		return 0;
	return -EAGAIN;
}

static int aw8601_send_pos(unsigned long pos)
{
	unsigned char buf[3];

	buf[0] = 0x03;
	buf[1] = (pos >> 8) & 0x03;
	buf[2] = pos & 0xFF;
	return aw8601_send(buf, sizeof(buf));
}

long AW8601xAF_Ioctl(struct file *a_pstFile, unsigned int a_u4Command,
		     unsigned long a_u4Param)
{
	struct stAF_MotorInfo stMotorInfo;
	unsigned char buf[3];

	memset(&stMotorInfo, 0, sizeof(stMotorInfo));

	switch (a_u4Command) {
	case AFIOC_G_MOTORINFO:
		stMotorInfo.u4CurrentPosition = g_u4CurrPosition;
		stMotorInfo.u4MacroPosition = g_u4AF_MACRO;
		stMotorInfo.u4InfPosition = g_u4AF_INF;
		stMotorInfo.bIsMotorMoving = 1;
		stMotorInfo.bIsMotorOpen = (g_pAF_Opened && *g_pAF_Opened > 0);
		stMotorInfo.bIsSupportSR = 1;
		if (copy_to_user((void __user *)a_u4Param, &stMotorInfo,
				 sizeof(stMotorInfo)))
			return 0;
		return 0;

	case AFIOC_T_MOVETO:
		if (a_u4Param > g_u4AF_MACRO || a_u4Param < g_u4AF_INF)
			return -EINVAL;
		if (!g_pAF_Opened || !g_pAF_SpinLock)
			return -EINVAL;
		if (*g_pAF_Opened == 0)
			return -EIO;
		if (*g_pAF_Opened == 1) {
			spin_lock(g_pAF_SpinLock);
			*g_pAF_Opened = 2;
			spin_unlock(g_pAF_SpinLock);
		}
		if (*g_pAF_Opened != 2)
			return 0;
		buf[0] = 0x03;
		buf[1] = (a_u4Param >> 8) & 0x03;
		buf[2] = a_u4Param & 0xFF;
		if (aw8601_send(buf, sizeof(buf)) < 0)
			return -EAGAIN;
		spin_lock(g_pAF_SpinLock);
		g_u4CurrPosition = a_u4Param;
		spin_unlock(g_pAF_SpinLock);
		return 0;

	case AFIOC_T_SETINFPOS:
		if (a_u4Param > 0x3FF)
			return -EINVAL;
		if (!g_pAF_SpinLock)
			return -EINVAL;
		spin_lock(g_pAF_SpinLock);
		g_u4AF_INF = a_u4Param;
		spin_unlock(g_pAF_SpinLock);
		return 0;

	case AFIOC_T_SETMACROPOS:
		if (a_u4Param > 0x3FF)
			return -EINVAL;
		if (!g_pAF_SpinLock)
			return -EINVAL;
		spin_lock(g_pAF_SpinLock);
		g_u4AF_MACRO = a_u4Param;
		spin_unlock(g_pAF_SpinLock);
		return 0;

	default:
		return -EPERM;
	}
}

int AW8601xAF_Release(struct inode *a_pstInode, struct file *a_pstFile)
{
	unsigned int motor_type;
	unsigned char buf[3];

	if (!g_pAF_Opened || !g_pAF_SpinLock)
		return 0;

	if (*g_pAF_Opened == 2) {
		motor_type = g_motor_type;
		if (motor_type == 1) {
			while (g_u4CurrPosition >= 0x33) {
				unsigned long step;
				unsigned long next;

				if (g_u4CurrPosition > 0x190)
					step = 70;
				else if (g_u4CurrPosition > 0xB4)
					step = 40;
				else
					step = 25;
				next = g_u4CurrPosition - step;
				aw8601_send_pos(next);
				g_u4CurrPosition = next;
				mdelay(10);
				if (!(g_u4CurrPosition >= 1 &&
				      g_u4CurrPosition <= 1023))
					break;
			}
		}

		buf[0] = 0x03;
		buf[1] = (motor_type == 0) ? 0x02 : 0x00;
		buf[2] = 0x00;
		aw8601_send(buf, sizeof(buf));
	}

	if (*g_pAF_Opened != 0) {
		spin_lock(g_pAF_SpinLock);
		*g_pAF_Opened = 0;
		spin_unlock(g_pAF_SpinLock);
	}
	return 0;
}

int AW8601xAF_PowerDown(struct i2c_client *pstAF_I2Cclient,
			int *pAF_Opened)
{
	unsigned char buf[2];

	g_pstAF_I2Cclient = pstAF_I2Cclient;
	g_pAF_Opened = pAF_Opened;

	if (pAF_Opened && *pAF_Opened >= 1)
		*pAF_Opened = 0;

	buf[0] = 0xED;
	buf[1] = 0xAB;
	if (aw8601_send(buf, sizeof(buf)) < 0)
		return -EAGAIN;

	buf[0] = 0x02;
	buf[1] = 0x01;
	if (aw8601_send(buf, sizeof(buf)) < 0)
		return -EAGAIN;

	return 0;
}

int AW8601xAF_SetI2Cclient(struct i2c_client *pstAF_I2Cclient,
			   spinlock_t *pAF_SpinLock, int *pAF_Opened)
{
	int loop = 0;
	int ret = -EINVAL;
	unsigned char chip_id = 0;
	unsigned char val;
	unsigned char buf[4];
	unsigned char w26, w27, algo, known;

	if (!pstAF_I2Cclient || !pAF_SpinLock || !pAF_Opened)
		return -EINVAL;

	g_pstAF_I2Cclient = pstAF_I2Cclient;
	g_pAF_SpinLock = pAF_SpinLock;
	g_pAF_Opened = pAF_Opened;

	while (1) {
		if (*g_pAF_Opened == 0)
			goto retry;
		if (*g_pAF_Opened != 1)
			return (loop < 5) ? 1 : -1;

		/* Wake up AW8601 */
		buf[0] = 0xED;
		buf[1] = 0xAB;
		if (aw8601_send(buf, 2) < 0)
			goto retry;

		/* Read chip ID */
		if (aw8601_read_reg(0x00, &chip_id) < 0)
			goto retry;

		if (chip_id == 0x03) {
			w26 = 1;
			w27 = 0x84;
			algo = 0x43;
			known = 1;
		} else if (chip_id == 0x41) {
			w26 = 0;
			w27 = 0x80;
			algo = 0x00;
			known = 1;
		} else {
			w26 = 0;
			w27 = 0x80;
			algo = 0x00;
			known = 0;
		}

		buf[0] = 0x02;
		buf[1] = 0x01;
		if (aw8601_send(buf, 2) < 0)
			goto retry;

		buf[0] = 0x02;
		buf[1] = 0x00;
		if (aw8601_send(buf, 2) < 0)
			goto retry;

		usleep_range(1000, 1200);

		if (known) {
			buf[0] = 0x06;
			buf[1] = w27;
			buf[2] = w26;
			buf[3] = algo;
			if (aw8601_send(buf, 4) < 0)
				goto retry;
		} else {
			if (aw8601_read_reg(0x02, &val) < 0)
				goto retry;
			val |= 0x02;
			buf[0] = 0x02;
			buf[1] = val;
			if (aw8601_send(buf, 2) < 0)
				goto retry;

			buf[0] = 0x06;
			buf[1] = 0x00;
			buf[2] = algo | (w26 << 6);
			if (aw8601_send(buf, 3) < 0)
				goto retry;
		}
		break;

retry:
		usleep_range(500, 1000);
		if (loop == 4)
			return -1;
		loop++;
		if (*g_pAF_Opened == 0)
			goto retry;
		continue;
	}

	/* Ramp the actuator to the initial position 394. */
	g_u4CurrPosition = 0;
	{
		unsigned long pos = 0;
		unsigned long next;

		while (pos != 394) {
			next = pos + 0x40;
			if (330 - pos < 0x40)
				next = 394;
			g_u4CurrPosition = next;
			aw8601_send_pos(next);
			msleep(5);
			pos = g_u4CurrPosition;
			if (!(pos >= 1 && pos <= 1023))
				break;
		}
	}

	g_motor_type = known ? 1 : 0;
	spin_lock(g_pAF_SpinLock);
	*g_pAF_Opened = 2;
	spin_unlock(g_pAF_SpinLock);

	return (loop < 5) ? 1 : -1;
}

int AW8601xAF_GetFileName(unsigned char *pFileName)
{
	pFileName[0] = '\0';
	return 1;
}
