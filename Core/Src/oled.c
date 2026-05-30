#include "OLED.h"
#include "OLED_Font.h"
#include "i2c.h"

/*
 * STM32F407 HAL版本 OLED驱动
 * 通信方式：硬件I2C1
 * SCL：PB6
 * SDA：PB7
 * OLED地址：0x78，也就是7位地址0x3C左移1位
 */
static uint16_t OLED_I2C_Address = (0x3C << 1);

uint8_t OLED_IsReady(void)
{
    if (HAL_I2C_IsDeviceReady(&hi2c1, 0x3C << 1, 3, 100) == HAL_OK)
    {
        OLED_I2C_Address = 0x3C << 1;
        return 1;
    }

    if (HAL_I2C_IsDeviceReady(&hi2c1, 0x3D << 1, 3, 100) == HAL_OK)
    {
        OLED_I2C_Address = 0x3D << 1;
        return 1;
    }

    return 0;
}

/**
  * @brief  OLED写命令
  * @param  Command 要写入的命令
  * @retval 无
  */
void OLED_WriteCommand(uint8_t Command)
{
    uint8_t buf[2] = {0x00, Command};
    HAL_I2C_Master_Transmit(&hi2c1, OLED_I2C_Address, buf, 2, 100);
}

/**
  * @brief  OLED写数据
  * @param  Data 要写入的数据
  * @retval 无
  */
void OLED_WriteData(uint8_t Data)
{
    uint8_t buf[2] = {0x40, Data};
    HAL_I2C_Master_Transmit(&hi2c1, OLED_I2C_Address, buf, 2, 100);
}

/**
  * @brief  OLED设置光标位置
  * @param  Y 以左上角为原点，向下方向的坐标，范围：0~7
  * @param  X 以左上角为原点，向右方向的坐标，范围：0~127
  * @retval 无
  */
void OLED_SetCursor(uint8_t Y, uint8_t X)
{
    OLED_WriteCommand(0xB0 | Y);
    OLED_WriteCommand(0x10 | ((X & 0xF0) >> 4));
    OLED_WriteCommand(0x00 | (X & 0x0F));
}

/**
  * @brief  OLED清屏
  * @param  无
  * @retval 无
  */
void OLED_Clear(void)
{
    uint8_t i, j;
    for (j = 0; j < 8; j++)
    {
        OLED_SetCursor(j, 0);
        for (i = 0; i < 128; i++)
        {
            OLED_WriteData(0x00);
        }
    }
}

/**
  * @brief  OLED显示一个字符
  * @param  Line 行位置，范围：1~4
  * @param  Column 列位置，范围：1~16
  * @param  Char 要显示的一个字符，范围：ASCII可见字符
  * @retval 无
  */
void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char)
{
    uint8_t i;

    OLED_SetCursor((Line - 1) * 2, (Column - 1) * 8);
    for (i = 0; i < 8; i++)
    {
        OLED_WriteData(OLED_F8x16[Char - ' '][i]);
    }

    OLED_SetCursor((Line - 1) * 2 + 1, (Column - 1) * 8);
    for (i = 0; i < 8; i++)
    {
        OLED_WriteData(OLED_F8x16[Char - ' '][i + 8]);
    }
}

/**
  * @brief  OLED显示字符串
  * @param  Line 起始行位置，范围：1~4
  * @param  Column 起始列位置，范围：1~16
  * @param  String 要显示的字符串，范围：ASCII可见字符
  * @retval 无
  */
void OLED_ShowString(uint8_t Line, uint8_t Column, char *String)
{
    uint8_t i;
    for (i = 0; String[i] != '\0'; i++)
    {
        OLED_ShowChar(Line, Column + i, String[i]);
    }
}

/**
  * @brief  OLED次方函数
  * @retval 返回值等于X的Y次方
  */
uint32_t OLED_Pow(uint32_t X, uint32_t Y)
{
    uint32_t Result = 1;
    while (Y--)
    {
        Result *= X;
    }
    return Result;
}

/**
  * @brief  OLED显示数字，十进制，正数
  * @param  Line 起始行位置，范围：1~4
  * @param  Column 起始列位置，范围：1~16
  * @param  Number 要显示的数字，范围：0~4294967295
  * @param  Length 要显示数字的长度，范围：1~10
  * @retval 无
  */
void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
    uint8_t i;
    for (i = 0; i < Length; i++)
    {
        OLED_ShowChar(Line, Column + i, Number / OLED_Pow(10, Length - i - 1) % 10 + '0');
    }
}

/**
  * @brief  OLED显示数字，十进制，带符号数
  * @param  Line 起始行位置，范围：1~4
  * @param  Column 起始列位置，范围：1~16
  * @param  Number 要显示的数字，范围：-2147483648~2147483647
  * @param  Length 要显示数字的长度，范围：1~10
  * @retval 无
  */
void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length)
{
    uint8_t i;
    uint32_t Number1;

    if (Number >= 0)
    {
        OLED_ShowChar(Line, Column, '+');
        Number1 = Number;
    }
    else
    {
        OLED_ShowChar(Line, Column, '-');
        Number1 = -Number;
    }

    for (i = 0; i < Length; i++)
    {
        OLED_ShowChar(Line, Column + i + 1, Number1 / OLED_Pow(10, Length - i - 1) % 10 + '0');
    }
}

/**
  * @brief  OLED显示数字，十六进制，正数
  * @param  Line 起始行位置，范围：1~4
  * @param  Column 起始列位置，范围：1~16
  * @param  Number 要显示的数字，范围：0~0xFFFFFFFF
  * @param  Length 要显示数字的长度，范围：1~8
  * @retval 无
  */
void OLED_ShowHexNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
    uint8_t i, SingleNumber;

    for (i = 0; i < Length; i++)
    {
        SingleNumber = Number / OLED_Pow(16, Length - i - 1) % 16;
        if (SingleNumber < 10)
        {
            OLED_ShowChar(Line, Column + i, SingleNumber + '0');
        }
        else
        {
            OLED_ShowChar(Line, Column + i, SingleNumber - 10 + 'A');
        }
    }
}

/**
  * @brief  OLED显示数字，二进制，正数
  * @param  Line 起始行位置，范围：1~4
  * @param  Column 起始列位置，范围：1~16
  * @param  Number 要显示的数字，范围：0~1111 1111 1111 1111
  * @param  Length 要显示数字的长度，范围：1~16
  * @retval 无
  */
void OLED_ShowBinNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
    uint8_t i;
    for (i = 0; i < Length; i++)
    {
        OLED_ShowChar(Line, Column + i, Number / OLED_Pow(2, Length - i - 1) % 2 + '0');
    }
}

/**
  * @brief  OLED初始化
  * @param  无
  * @retval 无
  */
void OLED_Init(void)
{
    HAL_Delay(100);

    if (OLED_IsReady() == 0)
    {
        return;
    }

    OLED_WriteCommand(0xAE);    /* 关闭显示 */

    OLED_WriteCommand(0xD5);    /* 设置显示时钟分频比/振荡器频率 */
    OLED_WriteCommand(0x80);

    OLED_WriteCommand(0xA8);    /* 设置多路复用率 */
    OLED_WriteCommand(0x3F);

    OLED_WriteCommand(0xD3);    /* 设置显示偏移 */
    OLED_WriteCommand(0x00);

    OLED_WriteCommand(0x40);    /* 设置显示开始行 */

    OLED_WriteCommand(0xA1);    /* 设置左右方向，0xA1正常，0xA0左右反置 */
    OLED_WriteCommand(0xC8);    /* 设置上下方向，0xC8正常，0xC0上下反置 */

    OLED_WriteCommand(0xDA);    /* 设置COM引脚硬件配置 */
    OLED_WriteCommand(0x12);

    OLED_WriteCommand(0x81);    /* 设置对比度控制 */
    OLED_WriteCommand(0xCF);

    OLED_WriteCommand(0xD9);    /* 设置预充电周期 */
    OLED_WriteCommand(0xF1);

    OLED_WriteCommand(0xDB);    /* 设置VCOMH取消选择级别 */
    OLED_WriteCommand(0x30);

    OLED_WriteCommand(0xA4);    /* 设置整个显示打开/关闭 */
    OLED_WriteCommand(0xA6);    /* 设置正常/倒转显示 */

    OLED_WriteCommand(0x8D);    /* 设置充电泵 */
    OLED_WriteCommand(0x14);

    OLED_WriteCommand(0xAF);    /* 开启显示 */

    OLED_Clear();
}
// 显示带正负号、保留两位小数的数据，例如 +25.34
// BME280 的温度数据单位是 0.01 摄氏度，所以需要拆成整数部分和小数部分显示


// 显示无符号、保留两位小数的数据，例如 045.67
// 湿度数据单位是 0.01 %RH，所以也需要拆成整数部分和小数部分显示
void OLED_ShowSignedFixed2(uint8_t line, uint8_t column, int32_t value, uint8_t int_len)
{
    uint32_t abs_value;

    // 先判断正负号，OLED 上显示 '+' 或 '-'
    if (value < 0)
    {
        OLED_ShowChar(line, column, '-');
        // 负数转成正数，方便后面统一拆分整数和小数
        abs_value = (uint32_t)(-value);
    }
    else
    {
        OLED_ShowChar(line, column, '+');
        abs_value = (uint32_t)value;
    }

    // abs_value / 100 是整数部分，abs_value % 100 是两位小数部分
    OLED_ShowNum(line, column + 1, abs_value / 100, int_len);
    OLED_ShowChar(line, column + 1 + int_len, '.');
    OLED_ShowNum(line, column + 2 + int_len, abs_value % 100, 2);
}
void OLED_ShowFixed2(uint8_t line, uint8_t column, uint32_t value, uint8_t int_len)
{
    // value / 100 是整数部分，value % 100 是两位小数部分
    OLED_ShowNum(line, column, value / 100, int_len);
    OLED_ShowChar(line, column + int_len, '.');
    OLED_ShowNum(line, column + int_len + 1, value % 100, 2);
}
void OLED_ShowBME280Data(const BME280_Data_t *data)
{
    // 温度：data->temperature 的单位是 0.01 摄氏度
    OLED_ShowString(1, 1, "T:");
    OLED_ShowSignedFixed2(1, 3, data->temperature, 2);
    OLED_ShowString(1, 9, " C");

    // 湿度：data->humidity 的单位是 0.01 %RH
    OLED_ShowString(2, 1, "H:");
    OLED_ShowFixed2(2, 3, data->humidity, 3);
    OLED_ShowString(2, 9, " %");

    // 气压：data->pressure 的单位是 Pa，除以 100 后约等于 hPa
    OLED_ShowString(3, 1, "P:");
    OLED_ShowNum(3, 3, data->pressure / 100, 4);
    OLED_ShowString(3, 7, " hPa");
}
 int32_t FloatToFixed2(float value)
{
    // 把 float 角度放大 100 倍，转换成 OLED_ShowSignedFixed2 可显示的定点数
    if (value >= 0.0f)
    {
        return (int32_t)(value * 100.0f + 0.5f);
    }
    else
    {
        return (int32_t)(value * 100.0f - 0.5f);
    }
}
void OLED_ShowMPU6050Data(float pitch, float roll, float yaw)
{
    // DMP 模式下显示完整三轴姿态角：俯仰角、横滚角、偏航角
    OLED_ShowString(1, 1, "Pitch:");
    OLED_ShowSignedFixed2(1, 7, FloatToFixed2(pitch), 3);

    OLED_ShowString(2, 1, "Roll :");
    OLED_ShowSignedFixed2(2, 7, FloatToFixed2(roll), 3);

    OLED_ShowString(3, 1, "Yaw  :");
    OLED_ShowSignedFixed2(3, 7, FloatToFixed2(yaw), 3);
}
void OLED_ShowDMPStage(uint8_t stage, char *text)
{
    // DMP 初始化过程较长，分步骤显示，便于定位卡在哪一步
    OLED_Clear();
    OLED_ShowString(1, 1, "DMP STEP:");
    OLED_ShowNum(1, 10, stage, 2);
    OLED_ShowString(2, 1, text);
    HAL_Delay(300);
}