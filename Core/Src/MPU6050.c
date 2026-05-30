#include "MPU6050.h"
#include "oled.h"
#include "inv_mpu_dmp_motion_driver.h"
#include "inv_mpu.h"
// DMP 坐标方向矩阵；当前为单位矩阵，表示不改变芯片坐标方向
 signed char mpu_orientation[9] = {1, 0, 0,
                                         0, 1, 0,
                                         0, 0, 1};
u8 MPU_Init(void)
{
    u8 res;

    MPU_Write_Byte(MPU_PWR_MGMT1_REG, 0x80);
    HAL_Delay(100);
    MPU_Write_Byte(MPU_PWR_MGMT1_REG, 0x00);
    MPU_Set_Gyro_Fsr(3);
    MPU_Set_Accel_Fsr(0);
    MPU_Set_Rate(50);
    MPU_Write_Byte(MPU_INT_EN_REG, 0x00);
    MPU_Write_Byte(MPU_USER_CTRL_REG, 0x00);
    MPU_Write_Byte(MPU_FIFO_EN_REG, 0x00);
    MPU_Write_Byte(MPU_INTBP_CFG_REG, 0x80);

    res = MPU_Read_Byte(MPU_DEVICE_ID_REG);
    if (res == MPU_ADDR)
    {
        MPU_Write_Byte(MPU_PWR_MGMT1_REG, 0x01);
        MPU_Write_Byte(MPU_PWR_MGMT2_REG, 0x00);
        MPU_Set_Rate(50);
        return 0;
    }

    return 1;
}

u8 MPU_Set_Gyro_Fsr(u8 fsr)
{
    return MPU_Write_Byte(MPU_GYRO_CFG_REG, (u8)(fsr << 3));
}

u8 MPU_Set_Accel_Fsr(u8 fsr)
{
    return MPU_Write_Byte(MPU_ACCEL_CFG_REG, (u8)(fsr << 3));
}

u8 MPU_Set_LPF(u16 lpf)
{
    u8 data;

    if (lpf >= 188)
        data = 1;
    else if (lpf >= 98)
        data = 2;
    else if (lpf >= 42)
        data = 3;
    else if (lpf >= 20)
        data = 4;
    else if (lpf >= 10)
        data = 5;
    else
        data = 6;

    return MPU_Write_Byte(MPU_CFG_REG, data);
}

u8 MPU_Set_Rate(u16 rate)
{
    u8 data;

    if (rate > 1000)
        rate = 1000;
    if (rate < 4)
        rate = 4;

    data = (u8)(1000 / rate - 1);
    if (MPU_Write_Byte(MPU_SAMPLE_RATE_REG, data))
        return 1;

    return MPU_Set_LPF(rate / 2);
}

u8 MPU_Set_Fifo(u8 sens)
{
    return MPU_Write_Byte(MPU_FIFO_EN_REG, sens);
}

short MPU_Get_Temperature(void)
{
    u8 buf[2];
    short raw;
    float temp;

    if (MPU_Read_Len(MPU_ADDR, MPU_TEMP_OUTH_REG, 2, buf))
        return 0;

    raw = (short)((u16)buf[0] << 8 | buf[1]);
    temp = 36.53f + ((float)raw) / 340.0f;
    return (short)(temp * 100.0f);
}

u8 MPU_Get_Gyroscope(short *gx, short *gy, short *gz)
{
    u8 buf[6];

    if (MPU_Read_Len(MPU_ADDR, MPU_GYRO_XOUTH_REG, 6, buf))
        return 1;

    *gx = (short)((u16)buf[0] << 8 | buf[1]);
    *gy = (short)((u16)buf[2] << 8 | buf[3]);
    *gz = (short)((u16)buf[4] << 8 | buf[5]);
    return 0;
}

/*
 * Read raw acceleration from MPU6050.
 * This function starts at ACCEL_XOUT_H(0x3B) and reads 6 bytes:
 * X high/low, Y high/low, Z high/low. The output unit is raw ADC count,
 * not g, so callers must convert it according to the configured accel range.
 */
u8 MPU_Get_Accelerometer(short *ax, short *ay, short *az)
{
    u8 buf[6];

    if (MPU_Read_Len(MPU_ADDR, MPU_ACCEL_XOUTH_REG, 6, buf))
        return 1;

    *ax = (short)((u16)buf[0] << 8 | buf[1]);
    *ay = (short)((u16)buf[2] << 8 | buf[3]);
    *az = (short)((u16)buf[4] << 8 | buf[5]);
    return 0;
}

u8 MPU_Write_Len(u8 addr, u8 reg, u8 len, u8 *buf)
{
    u8 retry;

    for (retry = 0; retry < 3; retry++)
    {
        if (HAL_I2C_Mem_Write(&MPU6050_I2C_HANDLE,
                              (uint16_t)(addr << 1),
                              reg,
                              I2C_MEMADD_SIZE_8BIT,
                              buf,
                              len,
                              MPU6050_I2C_TIMEOUT) == HAL_OK)
        {
            return 0;
        }
        HAL_Delay(2);
    }

    return 1;
}

u8 MPU_Read_Len(u8 addr, u8 reg, u8 len, u8 *buf)
{
    u8 retry;

    for (retry = 0; retry < 3; retry++)
    {
        if (HAL_I2C_Mem_Read(&MPU6050_I2C_HANDLE,
                             (uint16_t)(addr << 1),
                             reg,
                             I2C_MEMADD_SIZE_8BIT,
                             buf,
                             len,
                             MPU6050_I2C_TIMEOUT) == HAL_OK)
        {
            return 0;
        }
        HAL_Delay(2);
    }

    return 1;
}

u8 MPU_Write_Byte(u8 reg, u8 data)
{
    return MPU_Write_Len(MPU_ADDR, reg, 1, &data);
}

u8 MPU_Read_Byte(u8 reg)
{
    u8 data = 0;

    MPU_Read_Len(MPU_ADDR, reg, 1, &data);
    return data;
}


 HAL_StatusTypeDef MPU6050_ReadID(uint8_t *id, uint8_t *addr)
{
    HAL_StatusTypeDef status;

    // 先探测 AD0 接地时常用的 0x68 地址，读取 WHO_AM_I 寄存器 0x75
    status = HAL_I2C_Mem_Read(&hi2c1, (0x68 << 1), 0x75, I2C_MEMADD_SIZE_8BIT, id, 1, 100);
    if (status == HAL_OK)
    {
        *addr = 0x68;
        return HAL_OK;
    }

    // 如果 0x68 没响应，再探测 AD0 接高时的 0x69 地址
    status = HAL_I2C_Mem_Read(&hi2c1, (0x69 << 1), 0x75, I2C_MEMADD_SIZE_8BIT, id, 1, 100);
    if (status == HAL_OK)
    {
        *addr = 0x69;
        return HAL_OK;
    }

    *addr = 0;
    return status;
}
uint8_t MPU6050_DMPInitDebug(void)
{
    uint8_t res;

    // 第 1 步：初始化 MPU6050 驱动，包含复位、唤醒、基础量程和采样率配置
    OLED_ShowDMPStage(1, "MPU INIT");
    if (mpu_init() != 0)
        return 10;

    // 第 2 步：手动写 PWR_MGMT1，选择 PLL 时钟并确保芯片处于唤醒状态
    OLED_ShowDMPStage(2, "PWR1");
    if (MPU_Write_Byte(MPU_PWR_MGMT1_REG, 0x01) != 0)
        return 11;
    HAL_Delay(50);

    // 第 2 步补充：写 PWR_MGMT2，打开三轴陀螺仪和三轴加速度计
    OLED_ShowDMPStage(2, "PWR2");
    if (MPU_Write_Byte(MPU_PWR_MGMT2_REG, 0x00) != 0)
        return 12;
    HAL_Delay(50);

    // 第 2 步驱动状态同步：让 InvenSense 驱动记录当前启用的传感器
    OLED_ShowDMPStage(2, "SENSORS");
    res = mpu_set_sensors(INV_XYZ_GYRO | INV_XYZ_ACCEL);
    if (res)
        return 13;

    // 第 3 步：配置 FIFO 让 DMP 输出陀螺仪和加速度计相关数据
    OLED_ShowDMPStage(3, "FIFO CFG");
    res = mpu_configure_fifo(INV_XYZ_GYRO | INV_XYZ_ACCEL);
    if (res)
        return 2;

    // 第 4 步：设置 DMP/MPU 采样率，DEFAULT_MPU_HZ 在 inv_mpu.h 中定义
    OLED_ShowDMPStage(4, "RATE");
    res = mpu_set_sample_rate(DEFAULT_MPU_HZ);
    if (res)
        return 3;

    // 第 5 步：把 DMP 固件写入 MPU6050 内部 DMP 内存
    OLED_ShowDMPStage(5, "LOAD FW");
    res = dmp_load_motion_driver_firmware();
    if (res)
        return 4;

    // 第 6 步：设置芯片安装方向，当前使用单位矩阵，不做坐标轴变换
    OLED_ShowDMPStage(6, "ORIENT");
    res = dmp_set_orientation(inv_orientation_matrix_to_scalar(mpu_orientation));
    if (res)
        return 5;

    // 第 7 步：启用四元数、原始加速度、校准陀螺仪和陀螺仪自动校准功能
    OLED_ShowDMPStage(7, "FEATURE");
    res = dmp_enable_feature(DMP_FEATURE_6X_LP_QUAT |
                             DMP_FEATURE_SEND_RAW_ACCEL |
                             DMP_FEATURE_SEND_CAL_GYRO |
                             DMP_FEATURE_GYRO_CAL);
    if (res)
        return 6;

    // 第 8 步：设置 DMP FIFO 输出频率
    OLED_ShowDMPStage(8, "FIFO RATE");
    res = dmp_set_fifo_rate(DEFAULT_MPU_HZ);
    if (res)
        return 7;

    // 第 9 步：真正打开 DMP，后续就可以从 FIFO 中读取姿态数据
    OLED_ShowDMPStage(9, "DMP ON");
    res = mpu_set_dmp_state(1);
    if (res)
        return 9;

    // 清空旧 FIFO 数据，避免刚进入主循环时读到初始化阶段残留的数据包
    mpu_reset_fifo();
    return 0;
}
