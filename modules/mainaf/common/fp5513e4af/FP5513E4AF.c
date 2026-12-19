// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2019 MediaTek Inc.
 * FP5513E4AF voice coil motor driver (ported from RMX3630/doki)
 */

#include <linux/delay.h>
#include <linux/fs.h>
#include <linux/i2c.h>
#include <linux/uaccess.h>

#include "lens_info.h"

#define AF_DRVNAME "FP5513E4AF_DRV"
#define AF_I2C_SLAVE_ADDR 0x18

#define LOG_INF(format, args...) \
	pr_info(AF_DRVNAME " [%s] " format, __func__, ##args)
#define LOG_DBG(format, args...) \
	pr_debug(AF_DRVNAME " [%s] " format, __func__, ##args)

static struct i2c_client *g_pstAF_I2Cclient;
static int *g_pAF_Opened;
static spinlock_t *g_pAF_SpinLock;

static unsigned long g_u4AF_INF;
static unsigned long g_u4AF_MACRO = 1023;
static unsigned long g_u4CurrPosition;

static int s4AF_WriteReg(u16 a_u2Data)
{
	int i4RetValue = 0;
	char puSendCmd[2] = {
		(char)(a_u2Data >> 4),
		(char)((a_u2Data & 0xF) << 4)
	};

	g_pstAF_I2Cclient->addr = AF_I2C_SLAVE_ADDR >> 1;

	i4RetValue = i2c_master_send(g_pstAF_I2Cclient, puSendCmd, 2);
	LOG_DBG("s4AF_WriteReg: i4RetValue = %d\n", i4RetValue);
	if (i4RetValue < 0) {
		LOG_INF("I2C send failed (%d)!!\n", i4RetValue);
		return -1;
	}

	return 0;
}

static inline int getAFInfo(__user struct stAF_MotorInfo *pstMotorInfo)
{
	struct stAF_MotorInfo stMotorInfo;

	stMotorInfo.u4MacroPosition = g_u4AF_MACRO;
	stMotorInfo.u4InfPosition = g_u4AF_INF;
	stMotorInfo.u4CurrentPosition = g_u4CurrPosition;
	stMotorInfo.bIsSupportSR = 1;
	stMotorInfo.bIsMotorMoving = 1;
	stMotorInfo.bIsMotorOpen = (*g_pAF_Opened >= 1) ? 1 : 0;

	if (copy_to_user(pstMotorInfo, &stMotorInfo,
			 sizeof(struct stAF_MotorInfo)))
		LOG_INF("copy to user failed when getting motor information\n");

	return 0;
}

static int initAF(void)
{
	LOG_INF("+\n");

	if (*g_pAF_Opened == 1) {
		int i4RetValue;
		char puSendCmd1[2] = {(char)(0x80), (char)(0x00)};
		char puSendCmd2[2] = {(char)(0x00), (char)(0x00)};
		char puSendCmd3[2] = {(char)(0xEC), (char)(0xA3)};
		char puSendCmd4[2] = {(char)(0xA1), (char)(0x15)};
		char puSendCmd5[2] = {(char)(0xF2), (char)(0x00)};
		char puSendCmd6[2] = {(char)(0xDC), (char)(0x51)};

		g_pstAF_I2Cclient->addr = AF_I2C_SLAVE_ADDR >> 1;

		i4RetValue = i2c_master_send(g_pstAF_I2Cclient, puSendCmd1, 2);
		if (i4RetValue < 0)
			LOG_INF("puSendCmd1 send failed (%d).\n", i4RetValue);
		i4RetValue = i2c_master_send(g_pstAF_I2Cclient, puSendCmd2, 2);
		if (i4RetValue < 0)
			LOG_INF("puSendCmd2 send failed (%d).\n", i4RetValue);
		i4RetValue = i2c_master_send(g_pstAF_I2Cclient, puSendCmd3, 2);
		if (i4RetValue < 0)
			LOG_INF("puSendCmd3 send failed (%d).\n", i4RetValue);
		i4RetValue = i2c_master_send(g_pstAF_I2Cclient, puSendCmd4, 2);
		if (i4RetValue < 0)
			LOG_INF("puSendCmd4 send failed (%d).\n", i4RetValue);
		i4RetValue = i2c_master_send(g_pstAF_I2Cclient, puSendCmd5, 2);
		if (i4RetValue < 0)
			LOG_INF("puSendCmd5 send failed (%d).\n", i4RetValue);
		i4RetValue = i2c_master_send(g_pstAF_I2Cclient, puSendCmd6, 2);
		if (i4RetValue < 0)
			LOG_INF("puSendCmd6 send failed (%d).\n", i4RetValue);

		spin_lock(g_pAF_SpinLock);
		*g_pAF_Opened = 2;
		spin_unlock(g_pAF_SpinLock);
	}

	LOG_INF("-\n");
	return 0;
}

static inline int moveAF(unsigned long a_u4Position)
{
	int ret = 0;

	if (a_u4Position < 100 || a_u4Position > 1023)
		a_u4Position = 260;

	if (s4AF_WriteReg((unsigned short)a_u4Position) == 0) {
		g_u4CurrPosition = a_u4Position;
		ret = 0;
	} else {
		LOG_INF("set I2C failed when moving the motor\n");
		ret = -1;
	}
	LOG_DBG("fp5513 moveAF ret = %d, a_u4Position = %lu\n", ret, a_u4Position);

	return ret;
}

static inline int setAFInf(unsigned long a_u4Position)
{
	spin_lock(g_pAF_SpinLock);
	g_u4AF_INF = a_u4Position;
	spin_unlock(g_pAF_SpinLock);
	return 0;
}

static inline int setAFMacro(unsigned long a_u4Position)
{
	spin_lock(g_pAF_SpinLock);
	g_u4AF_MACRO = a_u4Position;
	spin_unlock(g_pAF_SpinLock);
	return 0;
}

long FP5513E4AF_Ioctl(struct file *a_pstFile, unsigned int a_u4Command,
		      unsigned long a_u4Param)
{
	long i4RetValue = 0;

	switch (a_u4Command) {
	case AFIOC_G_MOTORINFO:
		i4RetValue =
			getAFInfo((__user struct stAF_MotorInfo *)(a_u4Param));
		break;
	case AFIOC_T_MOVETO:
		i4RetValue = moveAF(a_u4Param);
		break;
	case AFIOC_T_SETINFPOS:
		i4RetValue = setAFInf(a_u4Param);
		break;
	case AFIOC_T_SETMACROPOS:
		i4RetValue = setAFMacro(a_u4Param);
		break;
	default:
		LOG_DBG("No CMD\n");
		i4RetValue = -EPERM;
		break;
	}

	return i4RetValue;
}

int FP5513E4AF_Release(struct inode *a_pstInode, struct file *a_pstFile)
{
	unsigned long currPosition = g_u4CurrPosition;

	LOG_INF("Start\n");

	if (*g_pAF_Opened == 2) {
		if (currPosition > 400) {
			s4AF_WriteReg(400);
			mdelay(12);
			currPosition = 400;
		}
		while (currPosition > 100) {
			if (currPosition > 260)
				currPosition -= 50;
			else
				currPosition -= 10;
			s4AF_WriteReg((unsigned short)currPosition);
			LOG_DBG("currPosition=%lu\n", currPosition);
			mdelay(7);
		}
		s4AF_WriteReg(0x80); /* Power down mode */
	}
	if (*g_pAF_Opened) {
		spin_lock(g_pAF_SpinLock);
		*g_pAF_Opened = 0;
		spin_unlock(g_pAF_SpinLock);
	}

	LOG_INF("End\n");
	return 0;
}

int FP5513E4AF_SetI2Cclient(struct i2c_client *pstAF_I2Cclient,
			    spinlock_t *pAF_SpinLock, int *pAF_Opened)
{
	g_pstAF_I2Cclient = pstAF_I2Cclient;
	g_pAF_SpinLock = pAF_SpinLock;
	g_pAF_Opened = pAF_Opened;

	initAF();

	return 1;
}

int FP5513E4AF_GetFileName(unsigned char *pFileName)
{
#if SUPPORT_GETTING_LENS_FOLDER_NAME
	char FilePath[256];
	char *FileString;

	sprintf(FilePath, "%s", __FILE__);
	FileString = strrchr(FilePath, '/');
	*FileString = '\0';
	FileString = (strrchr(FilePath, '/') + 1);
	strncpy(pFileName, FileString, AF_MOTOR_NAME);
	LOG_INF("FileName : %s\n", pFileName);
#else
	pFileName[0] = '\0';
#endif
	return 1;
}
