#ifndef __MPU6050_H
#define __MPU6050_H

#include "stm32f4xx_hal.h"
#include "i2c.h"
#include <stdint.h>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;

/* Shake alarm threshold in g, relative to the still-state 1g gravity.
 * Example: 0.6g means alarm when the acceleration magnitude is above 1.6g
 * or below 0.4g. Increase this value if the buzzer is too sensitive.
 */
#define SHAKE_THRESHOLD 0.6f
/* Shake delta threshold in g between two adjacent acceleration samples.
 * This is better for detecting hand shaking/swinging, because slow tilting may
 * keep the total acceleration close to 1g.
 */
#define SHAKE_DELTA_THRESHOLD 0.15f

#define MPU_SELF_TESTX_REG      0x0D
#define MPU_SELF_TESTY_REG      0x0E
#define MPU_SELF_TESTZ_REG      0x0F
#define MPU_SELF_TESTA_REG      0x10
#define MPU_SAMPLE_RATE_REG     0x19
#define MPU_CFG_REG             0x1A
#define MPU_GYRO_CFG_REG        0x1B
#define MPU_ACCEL_CFG_REG       0x1C
#define MPU_MOTION_DET_REG      0x1F
#define MPU_FIFO_EN_REG         0x23
#define MPU_I2CMST_CTRL_REG     0x24
#define MPU_INTBP_CFG_REG       0x37
#define MPU_INT_EN_REG          0x38
#define MPU_INT_STA_REG         0x3A
#define MPU_ACCEL_XOUTH_REG     0x3B
#define MPU_TEMP_OUTH_REG       0x41
#define MPU_GYRO_XOUTH_REG      0x43
#define MPU_USER_CTRL_REG       0x6A
#define MPU_PWR_MGMT1_REG       0x6B
#define MPU_PWR_MGMT2_REG       0x6C
#define MPU_FIFO_CNTH_REG       0x72
#define MPU_FIFO_CNTL_REG       0x73
#define MPU_FIFO_RW_REG         0x74
#define MPU_DEVICE_ID_REG       0x75

#ifndef MPU_ADDR
#define MPU_ADDR                0x68
#endif

#ifndef MPU6050_I2C_HANDLE
#define MPU6050_I2C_HANDLE      hi2c1
#endif

#ifndef MPU6050_I2C_TIMEOUT
#define MPU6050_I2C_TIMEOUT     500U
#endif

u8 MPU_Init(void);
u8 MPU_Write_Len(u8 addr, u8 reg, u8 len, u8 *buf);
u8 MPU_Read_Len(u8 addr, u8 reg, u8 len, u8 *buf);
u8 MPU_Write_Byte(u8 reg, u8 data);
u8 MPU_Read_Byte(u8 reg);

u8 MPU_Set_Gyro_Fsr(u8 fsr);
u8 MPU_Set_Accel_Fsr(u8 fsr);
u8 MPU_Set_LPF(u16 lpf);
u8 MPU_Set_Rate(u16 rate);
u8 MPU_Set_Fifo(u8 sens);

short MPU_Get_Temperature(void);
u8 MPU_Get_Gyroscope(short *gx, short *gy, short *gz);
u8 MPU_Get_Accelerometer(short *ax, short *ay, short *az);
HAL_StatusTypeDef MPU6050_ReadID(uint8_t *id, uint8_t *addr);
uint8_t MPU6050_DMPInitDebug(void);

#endif
