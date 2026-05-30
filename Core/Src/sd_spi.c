#include "sd_spi.h"
#include "spi.h"

#define SD_CS_GPIO_Port GPIOA
#define SD_CS_Pin       GPIO_PIN_4

#define SD_DUMMY_BYTE 0xFF

/* SD card commands */
#define CMD0    0   //复位
#define CMD1    1   
#define CMD8    8   //检查电压
#define CMD9    9
#define CMD10   10  
#define CMD12   12  
#define CMD16   16  
#define CMD17   17  
#define CMD24   24
#define CMD55   55
#define CMD58   58

#define ACMD41 (0x80 + 41)

/*SD卡类型*/
#define CT_MMC   0x01
#define CT_SD1   0x02
#define CT_SD2   0x04
#define CT_BLOCK 0x08

static uint8_t SD_Type = 0;

/*片段：低电平选中*/
static void SD_CS_LOW(void)
{
    HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_RESET);
}
/*片选：高电平释放*/
static void SD_CS_HIGH(void)
{
    HAL_GPIO_WritePin(SD_CS_GPIO_Port, SD_CS_Pin, GPIO_PIN_SET);
}
/*SPI发送一个字节，同时接收一个字节*/
static uint8_t SD_SPI_TxRx(uint8_t data)
{
    uint8_t rx_data=0xFF;

    HAL_SPI_TransmitReceive(&hspi1, &data, &rx_data, 1, 100);

    return rx_data;
}
/*释放SD卡并且给8个时钟*/
static void SD_Deselect(void)
{
    SD_CS_HIGH();
    SD_SPI_TxRx(SD_DUMMY_BYTE); //发送8个时钟
}
/*选中SD卡，并且等待SD卡空闲*/
static uint8_t SD_Select(void)
{
    uint32_t tick_start;
    uint8_t res;

    SD_CS_LOW();

    tick_start = HAL_GetTick();
    do
    {
        res = SD_SPI_TxRx(SD_DUMMY_BYTE);
        if (res == 0xFF)
        {
            return 0;
        }            
    } while ((HAL_GetTick() - tick_start) < 500); //等待500ms
    SD_Deselect();
    return 1; //超时
}
/*等待SD卡内部写入完成*/
static uint8_t SD_WaitReady(uint32_t timeout_ms)
{
    uint32_t tick_start;
    uint8_t res;

    tick_start = HAL_GetTick();
    do
    {
        res = SD_SPI_TxRx(SD_DUMMY_BYTE);
        if (res == 0xFF)
        {
            return 0;
        }            
    } while ((HAL_GetTick() - tick_start) <timeout_ms); //等待500ms
    return 1; //超时
}
/* 发送SD命令 */
static uint8_t SD_SendCmd(uint8_t cmd, uint32_t arg)
{
    uint8_t res;
    uint8_t crc;
    uint8_t i;

    /*
     * ACMD命令前面必须先发CMD55
     */
    if (cmd & 0x80)
    {
        cmd &= 0x7F;
        res = SD_SendCmd(CMD55, 0);

        if (res > 1)
        {
            return res;
        }
    }

    SD_Deselect();

    if (SD_Select() != 0)
    {
        return 0xFF;
    }

    /*
     * 命令包格式：
     * [0x40 | cmd] + [4字节参数] + [CRC]
     */
    SD_SPI_TxRx(0x40 | cmd);
    SD_SPI_TxRx((uint8_t)(arg >> 24));
    SD_SPI_TxRx((uint8_t)(arg >> 16));
    SD_SPI_TxRx((uint8_t)(arg >> 8));
    SD_SPI_TxRx((uint8_t)arg);

    /*
     * SPI模式下，只有CMD0和CMD8需要有效CRC
     * 其他命令可以先发0x01
     */
    crc = 0x01;

    if (cmd == CMD0)
    {
        crc = 0x95;
    }
    else if (cmd == CMD8)
    {
        crc = 0x87;
    }

    SD_SPI_TxRx(crc);

    /*
     * CMD12后面有一个额外的stuff byte
     */
    if (cmd == CMD12)
    {
        SD_SPI_TxRx(SD_DUMMY_BYTE);
    }

    /*
     * 等待响应
     */
    for (i = 0; i < 10; i++)
    {
        res = SD_SPI_TxRx(SD_DUMMY_BYTE);

        if ((res & 0x80) == 0)
        {
            return res;
        }
    }

    return 0xFF;
}

/* 接收一个512字节数据块 */
static uint8_t SD_ReceiveDataBlock(uint8_t *buff, uint32_t len)
{
    uint8_t token;
    uint32_t tick_start;
    uint32_t i;

    tick_start = HAL_GetTick();

    /*
     * 等待数据开始令牌0xFE
     */
    do
    {
        token = SD_SPI_TxRx(SD_DUMMY_BYTE);

        if (token == 0xFE)
        {
            break;
        }
    }
    while ((HAL_GetTick() - tick_start) < 200);

    if (token != 0xFE)
    {
        return 1;
    }

    /*
     * 读取数据
     */
    for (i = 0; i < len; i++)
    {
        buff[i] = SD_SPI_TxRx(SD_DUMMY_BYTE);
    }

    /*
     * 丢弃2字节CRC
     */
    SD_SPI_TxRx(SD_DUMMY_BYTE);
    SD_SPI_TxRx(SD_DUMMY_BYTE);

    return 0;
}

/* 发送一个512字节数据块 */
static uint8_t SD_SendDataBlock(const uint8_t *buff, uint8_t token)
{
    uint8_t resp;
    uint32_t i;

    if (SD_WaitReady(500) != 0)
    {
        return 1;
    }

    /*
     * 发送数据开始令牌
     * 写单块时为0xFE
     */
    SD_SPI_TxRx(token);

    if (token != 0xFD)
    {
        for (i = 0; i < 512; i++)
        {
            SD_SPI_TxRx(buff[i]);
        }

        /*
         * 发送假CRC
         */
        SD_SPI_TxRx(SD_DUMMY_BYTE);
        SD_SPI_TxRx(SD_DUMMY_BYTE);

        /*
         * 读取数据响应
         * 低5位为0x05表示SD卡接受数据
         */
        resp = SD_SPI_TxRx(SD_DUMMY_BYTE);

        if ((resp & 0x1F) != 0x05)
        {
            return 2;
        }
    }

    return 0;
}

/* 初始化SD卡 */
uint8_t SD_SPI_InitCard(void)
{
    uint8_t i;
    uint8_t cmd;
    uint8_t ty;
    uint8_t ocr[4];
    uint32_t tick_start;

    SD_Type = 0;
    ty = 0;

    /*
     * 上电后CS先拉高，发送至少74个时钟
     * 这里发10个0xFF，也就是80个时钟
     */
    SD_CS_HIGH();
    HAL_Delay(10);

    for (i = 0; i < 10; i++)
    {
        SD_SPI_TxRx(SD_DUMMY_BYTE);
    }

    /*
     * CMD0：让SD卡进入SPI模式
     * 正常返回0x01
     */
    if (SD_SendCmd(CMD0, 0) == 0x01)
    {
        /*
         * CMD8：判断是否为SD V2卡
         */
        if (SD_SendCmd(CMD8, 0x000001AA) == 0x01)
        {
            for (i = 0; i < 4; i++)
            {
                ocr[i] = SD_SPI_TxRx(SD_DUMMY_BYTE);
            }

            /*
             * 返回值最后两字节应该是0x01AA
             */
            if (ocr[2] == 0x01 && ocr[3] == 0xAA)
            {
                tick_start = HAL_GetTick();

                /*
                 * ACMD41：等待初始化完成
                 */
                while ((HAL_GetTick() - tick_start) < 1000)
                {
                    if (SD_SendCmd(ACMD41, 0x40000000) == 0)
                    {
                        break;
                    }
                }

                /*
                 * CMD58：读取OCR，判断是否为SDHC/SDXC
                 */
                if ((HAL_GetTick() - tick_start) < 1000 &&
                    SD_SendCmd(CMD58, 0) == 0)
                {
                    for (i = 0; i < 4; i++)
                    {
                        ocr[i] = SD_SPI_TxRx(SD_DUMMY_BYTE);
                    }

                    ty = CT_SD2;

                    if (ocr[0] & 0x40)
                    {
                        ty |= CT_BLOCK;
                    }
                }
            }
        }
        else
        {
            /*
             * 老卡流程
             */
            if (SD_SendCmd(ACMD41, 0) <= 1)
            {
                ty = CT_SD1;
                cmd = ACMD41;
            }
            else
            {
                ty = CT_MMC;
                cmd = CMD1;
            }

            tick_start = HAL_GetTick();

            while ((HAL_GetTick() - tick_start) < 1000)
            {
                if (SD_SendCmd(cmd, 0) == 0)
                {
                    break;
                }
            }

            if ((HAL_GetTick() - tick_start) >= 1000 ||
                SD_SendCmd(CMD16, 512) != 0)
            {
                ty = 0;
            }
        }
    }

    SD_Type = ty;

    SD_Deselect();

    if (ty == 0)
    {
        return SD_SPI_ERROR;
    }

    return SD_SPI_OK;
}

/* 读取多个扇区 */
uint8_t SD_SPI_ReadBlocks(uint8_t *buff, uint32_t sector, uint32_t count)
{
    uint32_t i;

    if (buff == 0 || count == 0)
    {
        return SD_SPI_ERROR;
    }

    if (SD_Type == 0)
    {
        return SD_SPI_ERROR;
    }

    for (i = 0; i < count; i++)
    {
        uint32_t addr;

        /*
         * SDHC/SDXC使用扇区地址
         * 老卡使用字节地址
         */
        if (SD_Type & CT_BLOCK)
        {
            addr = sector;
        }
        else
        {
            addr = sector * 512U;
        }

        if (SD_SendCmd(CMD17, addr) != 0)
        {
            SD_Deselect();
            return SD_SPI_ERROR;
        }

        if (SD_ReceiveDataBlock(buff, 512) != 0)
        {
            SD_Deselect();
            return SD_SPI_ERROR;
        }

        SD_Deselect();

        buff += 512;
        sector++;
    }

    return SD_SPI_OK;
}

/* 写入多个扇区 */
uint8_t SD_SPI_WriteBlocks(const uint8_t *buff, uint32_t sector, uint32_t count)
{
    uint32_t i;

    if (buff == 0 || count == 0)
    {
        return SD_SPI_ERROR;
    }

    if (SD_Type == 0)
    {
        return SD_SPI_ERROR;
    }

    for (i = 0; i < count; i++)
    {
        uint32_t addr;

        if (SD_Type & CT_BLOCK)
        {
            addr = sector;
        }
        else
        {
            addr = sector * 512U;
        }

        if (SD_SendCmd(CMD24, addr) != 0)
        {
            SD_Deselect();
            return SD_SPI_ERROR;
        }

        if (SD_SendDataBlock(buff, 0xFE) != 0)
        {
            SD_Deselect();
            return SD_SPI_ERROR;
        }

        if (SD_WaitReady(500) != 0)
        {
            SD_Deselect();
            return SD_SPI_ERROR;
        }

        SD_Deselect();

        buff += 512;
        sector++;
    }

    return SD_SPI_OK;
}

/* 等待SD卡写入完成 */
uint8_t SD_SPI_Sync(void)
{
    uint8_t res;

    res = SD_Select();

    if (res == 0)
    {
        res = SD_WaitReady(500);
    }

    SD_Deselect();

    return res;
}
