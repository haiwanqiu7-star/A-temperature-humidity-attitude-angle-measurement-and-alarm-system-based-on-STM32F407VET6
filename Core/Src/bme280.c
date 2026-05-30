#include "bme280.h"
#include "i2c.h"

/* ========================= BME280 寄存器地址定义 ========================= */

/*
    BME280 的芯片 ID 寄存器
    读这个寄存器可以判断芯片是否存在
*/
#define BME280_REG_ID          0xD0

/*
    软件复位寄存器
    向 0xE0 写入 0xB6 可以复位 BME280
*/
#define BME280_REG_RESET       0xE0

/*
    湿度控制寄存器
    用来配置湿度过采样
*/
#define BME280_REG_CTRL_HUM    0xF2

/*
    状态寄存器
    可以用来判断芯片是否正在测量
    本代码暂时没有用到它
*/
#define BME280_REG_STATUS      0xF3

/*
    温度和气压控制寄存器
    用来配置温度过采样、气压过采样、工作模式
*/
#define BME280_REG_CTRL_MEAS   0xF4

/*
    配置寄存器
    用来配置 standby 时间、IIR 滤波等
*/
#define BME280_REG_CONFIG      0xF5

/*
    数据寄存器起始地址
    从 0xF7 开始连续读 8 个字节，可以得到：
    气压原始数据、温度原始数据、湿度原始数据
*/
#define BME280_REG_PRESS_MSB   0xF7


/* ========================= BME280 固定值定义 ========================= */

/*
    BME280 正常芯片 ID 为 0x60
*/
#define BME280_CHIP_ID         0x60

/*
    BME280 软件复位命令
*/
#define BME280_RESET_VALUE     0xB6


/* ========================= 出厂校准参数 ========================= */

/*
    BME280 读出来的温度、气压、湿度不是直接能用的真实值，
    而是原始 ADC 数据。

    必须使用芯片内部出厂写好的校准参数进行补偿计算，
    才能得到真正的温度、气压、湿度。

    dig_Tx：温度补偿参数
    dig_Px：气压补偿参数
    dig_Hx：湿度补偿参数
*/

static uint16_t dig_T1;
static int16_t  dig_T2;
static int16_t  dig_T3;

static uint16_t dig_P1;
static int16_t  dig_P2;
static int16_t  dig_P3;
static int16_t  dig_P4;
static int16_t  dig_P5;
static int16_t  dig_P6;
static int16_t  dig_P7;
static int16_t  dig_P8;
static int16_t  dig_P9;

static uint8_t  dig_H1;
static int16_t  dig_H2;
static uint8_t  dig_H3;
static int16_t  dig_H4;
static int16_t  dig_H5;
static int8_t   dig_H6;

/*
    t_fine 是温度补偿过程中产生的中间变量。

    注意：
    气压和湿度补偿计算也要用到 t_fine，
    所以每次读取数据时，必须先计算温度，再计算气压和湿度。
*/
static int32_t t_fine;


/* ========================= 底层 I2C 读写函数 ========================= */

/*
    向 BME280 的某一个寄存器写入 1 个字节数据

    参数：
    reg   ：寄存器地址
    value ：要写入的数据
*/
static HAL_StatusTypeDef BME280_WriteReg(uint8_t reg, uint8_t value)
{
    return HAL_I2C_Mem_Write(&hi2c1,                  // 使用 I2C1
                             BME280_I2C_ADDR,         // BME280 I2C 地址
                             reg,                     // 寄存器地址
                             I2C_MEMADD_SIZE_8BIT,    // 寄存器地址长度为 8 位
                             &value,                  // 要写入的数据地址
                             1,                       // 写入 1 个字节
                             100);                    // 超时时间 100ms
}


/*
    从 BME280 的某一个寄存器读取 1 个字节数据

    参数：
    reg   ：寄存器地址
    value ：读取到的数据保存位置
*/
static HAL_StatusTypeDef BME280_ReadReg(uint8_t reg, uint8_t *value)
{
    return HAL_I2C_Mem_Read(&hi2c1,
                            BME280_I2C_ADDR,
                            reg,
                            I2C_MEMADD_SIZE_8BIT,
                            value,
                            1,
                            100);
}


/*
    从 BME280 的某一个寄存器开始，连续读取多个字节

    参数：
    reg ：起始寄存器地址
    buf ：读取数据保存数组
    len ：读取长度
*/
static HAL_StatusTypeDef BME280_ReadRegs(uint8_t reg, uint8_t *buf, uint16_t len)
{
    return HAL_I2C_Mem_Read(&hi2c1,
                            BME280_I2C_ADDR,
                            reg,
                            I2C_MEMADD_SIZE_8BIT,
                            buf,
                            len,
                            100);
}


/* ========================= 对外函数：读取 ID ========================= */

HAL_StatusTypeDef BME280_ReadID(uint8_t *id)
{
    return BME280_ReadReg(BME280_REG_ID, id);
}


/* ========================= 读取出厂校准参数 ========================= */

/*
    BME280 的校准参数分布在两个区域：

    0x88 ~ 0xA1
    0xE1 ~ 0xE7

    这些参数是 Bosch 出厂时写进芯片内部的，
    用户不能修改，但是必须读取出来参与补偿计算。
*/
static HAL_StatusTypeDef BME280_ReadCalibrationData(void)
{
    uint8_t calib1[26];
    uint8_t calib2[7];

    /*
        读取第一段校准参数：
        0x88 ~ 0xA1，共 26 个字节
    */
    if (BME280_ReadRegs(0x88, calib1, 26) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /*
        读取第二段校准参数：
        0xE1 ~ 0xE7，共 7 个字节
    */
    if (BME280_ReadRegs(0xE1, calib2, 7) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /*
        温度校准参数
        注意：
        BME280 内部数据是小端格式，
        低字节在前，高字节在后。
    */
    dig_T1 = (uint16_t)((calib1[1] << 8) | calib1[0]);
    dig_T2 = (int16_t)((calib1[3] << 8) | calib1[2]);
    dig_T3 = (int16_t)((calib1[5] << 8) | calib1[4]);

    /*
        气压校准参数
    */
    dig_P1 = (uint16_t)((calib1[7] << 8) | calib1[6]);
    dig_P2 = (int16_t)((calib1[9] << 8) | calib1[8]);
    dig_P3 = (int16_t)((calib1[11] << 8) | calib1[10]);
    dig_P4 = (int16_t)((calib1[13] << 8) | calib1[12]);
    dig_P5 = (int16_t)((calib1[15] << 8) | calib1[14]);
    dig_P6 = (int16_t)((calib1[17] << 8) | calib1[16]);
    dig_P7 = (int16_t)((calib1[19] << 8) | calib1[18]);
    dig_P8 = (int16_t)((calib1[21] << 8) | calib1[20]);
    dig_P9 = (int16_t)((calib1[23] << 8) | calib1[22]);

    /*
        湿度校准参数
        湿度参数的存储方式比温度、气压稍微复杂一点。
    */
    dig_H1 = calib1[25];

    dig_H2 = (int16_t)((calib2[1] << 8) | calib2[0]);
    dig_H3 = calib2[2];

    /*
        dig_H4 和 dig_H5 是 12 位有符号数据，
        需要按照手册要求进行拼接。
    */
    dig_H4 = (int16_t)(((int16_t)((int8_t)calib2[3]) << 4) |
                       (calib2[4] & 0x0F));

    dig_H5 = (int16_t)(((int16_t)((int8_t)calib2[5]) << 4) |
                       (calib2[4] >> 4));

    dig_H6 = (int8_t)calib2[6];

    return HAL_OK;
}


/* ========================= 温度补偿计算 ========================= */

/*
    功能：
    将 BME280 读出的温度原始 ADC 值转换成真实温度。

    参数：
    adc_T：温度原始值

    返回值：
    温度，单位是 0.01 ℃
    例如返回 2534，表示 25.34 ℃
*/
static int32_t BME280_Compensate_T(int32_t adc_T)
{
    int32_t var1, var2, T;

    var1 = ((((adc_T >> 3) - ((int32_t)dig_T1 << 1))) *
            ((int32_t)dig_T2)) >> 11;

    var2 = (((((adc_T >> 4) - ((int32_t)dig_T1)) *
              ((adc_T >> 4) - ((int32_t)dig_T1))) >> 12) *
            ((int32_t)dig_T3)) >> 14;

    /*
        t_fine 是后续气压、湿度补偿也要用到的变量
    */
    t_fine = var1 + var2;

    /*
        计算真实温度
    */
    T = (t_fine * 5 + 128) >> 8;

    return T;
}


/* ========================= 气压补偿计算 ========================= */

/*
    功能：
    将 BME280 读出的气压原始 ADC 值转换成真实气压。

    参数：
    adc_P：气压原始值

    返回值：
    气压，单位 Pa
    例如返回 100725，表示 100725 Pa
*/
static uint32_t BME280_Compensate_P(int32_t adc_P)
{
    int64_t var1, var2, p;

    var1 = ((int64_t)t_fine) - 128000;
    var2 = var1 * var1 * (int64_t)dig_P6;
    var2 = var2 + ((var1 * (int64_t)dig_P5) << 17);
    var2 = var2 + (((int64_t)dig_P4) << 35);

    var1 = ((var1 * var1 * (int64_t)dig_P3) >> 8) +
           ((var1 * (int64_t)dig_P2) << 12);

    var1 = (((((int64_t)1) << 47) + var1)) * ((int64_t)dig_P1) >> 33;

    /*
        防止除以 0
    */
    if (var1 == 0)
    {
        return 0;
    }

    p = 1048576 - adc_P;
    p = (((p << 31) - var2) * 3125) / var1;

    var1 = (((int64_t)dig_P9) * (p >> 13) * (p >> 13)) >> 25;
    var2 = (((int64_t)dig_P8) * p) >> 19;

    p = ((p + var1 + var2) >> 8) + (((int64_t)dig_P7) << 4);

    /*
        这里右移 8 位之后，单位就是 Pa
    */
    return (uint32_t)(p >> 8);
}


/* ========================= 湿度补偿计算 ========================= */

/*
    功能：
    将 BME280 读出的湿度原始 ADC 值转换成真实湿度。

    参数：
    adc_H：湿度原始值

    返回值：
    湿度，单位是 0.01 %RH
    例如返回 4567，表示 45.67 %RH
*/
static uint32_t BME280_Compensate_H(int32_t adc_H)
{
    int32_t v_x1_u32r;

    v_x1_u32r = t_fine - 76800;

    v_x1_u32r =
        (((((adc_H << 14) - (((int32_t)dig_H4) << 20) -
            (((int32_t)dig_H5) * v_x1_u32r)) + 16384) >> 15) *
         (((((((v_x1_u32r * ((int32_t)dig_H6)) >> 10) *
              (((v_x1_u32r * ((int32_t)dig_H3)) >> 11) + 32768)) >> 10) +
            2097152) * ((int32_t)dig_H2) + 8192) >> 14));

    v_x1_u32r =
        v_x1_u32r -
        (((((v_x1_u32r >> 15) * (v_x1_u32r >> 15)) >> 7) *
          ((int32_t)dig_H1)) >> 4);

    /*
        湿度不能小于 0
    */
    if (v_x1_u32r < 0)
    {
        v_x1_u32r = 0;
    }

    /*
        湿度不能大于 100%
    */
    if (v_x1_u32r > 419430400)
    {
        v_x1_u32r = 419430400;
    }

    /*
        Bosch 原始公式输出的是 Q22.10 格式。

        这里转换成 0.01%RH：
        例如 45.67%RH -> 返回 4567
    */
    return (uint32_t)((v_x1_u32r >> 12) * 100 / 1024);
}


/* ========================= BME280 初始化 ========================= */

/*
    BME280_Init()

    初始化流程：
    1. 等待 BME280 上电稳定
    2. 检查 I2C 设备是否在线
    3. 读取芯片 ID，判断是不是 BME280
    4. 软件复位
    5. 读取出厂校准参数
    6. 配置湿度、温度、气压采样
    7. 配置正常工作模式
*/
HAL_StatusTypeDef BME280_Init(void)
{
    uint8_t id;

    /*
        上电后稍微延时，让传感器稳定
    */
    HAL_Delay(10);

    /*
        检查 I2C 总线上是否能找到 BME280
    */
    if (HAL_I2C_IsDeviceReady(&hi2c1, BME280_I2C_ADDR, 3, 100) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /*
        读取芯片 ID
    */
    if (BME280_ReadID(&id) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /*
        BME280 的 ID 应该是 0x60
    */
    if (id != BME280_CHIP_ID)
    {
        return HAL_ERROR;
    }

    /*
        软件复位
    */
    if (BME280_WriteReg(BME280_REG_RESET, BME280_RESET_VALUE) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /*
        复位后等待芯片重新稳定
    */
    HAL_Delay(10);

    /*
        读取芯片内部出厂校准参数
    */
    if (BME280_ReadCalibrationData() != HAL_OK)
    {
        return HAL_ERROR;
    }

    /*
        配置湿度过采样 x1

        ctrl_hum[2:0] = 001
        0x01 = 湿度过采样 x1
    */
    if (BME280_WriteReg(BME280_REG_CTRL_HUM, 0x01) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /*
        配置 config 寄存器

        0xA0 = 1010 0000

        t_sb[2:0] = 101  -> standby 时间 1000ms
        filter[2:0] = 000 -> IIR 滤波关闭
        spi3w_en = 0      -> 关闭 3 线 SPI
    */
    if (BME280_WriteReg(BME280_REG_CONFIG, 0xA0) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /*
        配置 ctrl_meas 寄存器

        0x27 = 0010 0111

        osrs_t[2:0] = 001 -> 温度过采样 x1
        osrs_p[2:0] = 001 -> 气压过采样 x1
        mode[1:0]   = 11  -> normal mode 正常模式
    */
    if (BME280_WriteReg(BME280_REG_CTRL_MEAS, 0x27) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /*
        等待第一次测量完成
    */
    HAL_Delay(100);

    return HAL_OK;
}


/* ========================= 读取 BME280 数据 ========================= */

/*
    BME280_ReadData()

    功能：
    读取 BME280 的温度、气压、湿度。

    参数：
    data：保存测量结果的结构体指针

    返回：
    HAL_OK    ：读取成功
    HAL_ERROR ：读取失败
*/
HAL_StatusTypeDef BME280_ReadData(BME280_Data_t *data)
{
    uint8_t buf[8];

    int32_t adc_P;
    int32_t adc_T;
    int32_t adc_H;

    /*
        判断传入的指针是否合法
    */
    if (data == NULL)
    {
        return HAL_ERROR;
    }

    /*
        从 0xF7 开始连续读取 8 个字节：

        buf[0] 0xF7 press_msb
        buf[1] 0xF8 press_lsb
        buf[2] 0xF9 press_xlsb

        buf[3] 0xFA temp_msb
        buf[4] 0xFB temp_lsb
        buf[5] 0xFC temp_xlsb

        buf[6] 0xFD hum_msb
        buf[7] 0xFE hum_lsb
    */
    if (BME280_ReadRegs(BME280_REG_PRESS_MSB, buf, 8) != HAL_OK)
    {
        return HAL_ERROR;
    }

    /*
        拼接气压原始数据，20 位
    */
    adc_P = ((int32_t)buf[0] << 12) |
            ((int32_t)buf[1] << 4) |
            ((int32_t)buf[2] >> 4);

    /*
        拼接温度原始数据，20 位
    */
    adc_T = ((int32_t)buf[3] << 12) |
            ((int32_t)buf[4] << 4) |
            ((int32_t)buf[5] >> 4);

    /*
        拼接湿度原始数据，16 位
    */
    adc_H = ((int32_t)buf[6] << 8) |
            ((int32_t)buf[7]);

    /*
        注意顺序：
        必须先计算温度，因为气压和湿度补偿都依赖 t_fine。
    */
    // 这里真正修改 main.c 传进来的 bme_data.temperature，单位是 0.01 摄氏度
    data->temperature = BME280_Compensate_T(adc_T);
    // 这里真正修改 main.c 传进来的 bme_data.pressure，单位是 Pa
    data->pressure    = BME280_Compensate_P(adc_P);
    // 这里真正修改 main.c 传进来的 bme_data.humidity，单位是 0.01 %RH
    data->humidity    = BME280_Compensate_H(adc_H);

    return HAL_OK;
}



