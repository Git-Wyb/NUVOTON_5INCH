#include <stdio.h>
#include "NUC970.h"
#include "sys.h"
#include "usbd.h"
#include "vcom_serial.h"
#include "usbd_cdc_test.h"
#if 1
/***********************函数声明**************************/
extern void USBD_IRQHandler(void);
/***********************全局变量定义**************************/
uint16_t gCtrlSignal = 0;     /* BIT0: DTR(Data Terminal Ready) , BIT1: RTS(Request To Send) */
STR_VCOM_LINE_CODING gLineCoding = {115200, 0, 0, 8};   /* Baud rate : 115200*/
__align(4) uint8_t gUsbRxBuf[64] = {0};
uint32_t gu32RxSize = 0;
uint32_t gu32TxSize = 0;
volatile int8_t gi8BulkInReady = 0;
volatile int8_t gi8BulkOutReady = 0;
//串口数据传输
void VCOM_TransferData(void)
{
    int32_t i;

    //接收到数据后，发送回去
    //此时收到的数据已经在 
    //    void USBD_IRQHandler(void)
    //		USB中断中复制到gUsbRxBuf数组里了
    if (gi8BulkOutReady) 
    {
        for (i = 0; i < gu32RxSize; i++)
            USBD->EP[EPA].ep.EPDAT_BYTE = gUsbRxBuf[i];
        
        gi8BulkOutReady = 0; /* Clear bulk out ready flag */
        USBD->EP[EPA].EPRSPCTL = USB_EP_RSPCTL_SHORTTXEN;    // packet end
        USBD->EP[EPA].EPTXCNT = gu32RxSize;
        USBD_ENABLE_EP_INT(EPA, USBD_EPINTEN_INTKIEN_Msk);
        while(1)
        {
            if (gi8BulkInReady)
            {
                gi8BulkInReady = 0;
                break;
            }
        }
    }
}

uint8_t tx_buff[32] = {'(', 'R', ')'};
void vcom_tx_data(uint8_t *buf, uint8_t len)
{
    int32_t i;
    for (i = 0; i < len; i++)
        USBD->EP[EPA].ep.EPDAT_BYTE = buf[i];
        
    gi8BulkOutReady = 0; /* Clear bulk out ready flag */
    USBD->EP[EPA].EPRSPCTL = USB_EP_RSPCTL_SHORTTXEN;    // packet end
    USBD->EP[EPA].EPTXCNT = len;
    USBD_ENABLE_EP_INT(EPA, USBD_EPINTEN_INTKIEN_Msk);
    while(1)
    {
        if (gi8BulkInReady)
        {
            gi8BulkInReady = 0;
            break;
        }
    }
}

uint16_t DecAscii_To_Decimal(uint8_t *str, uint8_t len)
{
    uint16_t decnum = 0;
    
    switch(len)
    {
        case 1:
            decnum = str[0] - '0';
            break;
        case 2:
            decnum = ((str[0] - '0')*10) + (str[1] - '0');
            break;
        case 3:
            decnum = ((str[0] - '0')*100) + ((str[1] - '0')*10) + (str[2] - '0');
            break;
        case 4:
            decnum = ((str[0] - '0')*1000) + ((str[1] - '0')*100) + ((str[2] - '0')*10) + (str[3] - '0');
            break;
        case 5:
            decnum = ((str[0] - '0')*10000) + ((str[1] - '0')*1000) + ((str[2] - '0')*100) + ((str[3] - '0')*10) + (str[4] - '0');
            break;
    }
    return decnum;
}

void USBD_ForceDeviceMode(void);
void vcom_rx_data(void);
uint32_t hash_10to4_standard(const uint8_t in[10]);
unsigned char HexToAscii(unsigned char hex);
extern uint8_t MODE_WORKTEST ;
uint16_t MaNum = 0;
uint8_t flag_check = 0;

uint8_t R_CheckSum[5] = {0};
uint8_t Write_CheckSum[6] = {0};
uint8_t rstep = 0;
void SpiFlash_Write_CheckSum(uint8_t *dbuff, uint8_t len);
void SpiFlash_Read_CheckSum(uint8_t *rbuff, uint8_t len);
uint8_t SpiFlash_Read_UID(uint8_t *uid_buf);
uint8_t UIDBUF[10] = {0};
void delay_ms(uint32_t i);
void lcd_printf_new(const char *fmt,...);
void SetZuobiao(uint16_t x_x,uint16_t x_y);
void Backlinght_Control_Init_HARDV4(uint8_t x_level);
void check_sw5(void);
void usbd_cdc_test(void)
{
    uint8_t calCheckSum[4] = {0};
    uint8_t ReadUidCheckSum[6] = {0};
    uint8_t i = 0, flag_check_err = 0;
    uint32_t calsum = 0;
    SpiFlash_Read_UID(UIDBUF);
    delay_ms(10);
    SpiFlash_Read_CheckSum(ReadUidCheckSum, 6);
    UIDBUF[8] = ReadUidCheckSum[0];
    UIDBUF[9] = ReadUidCheckSum[1];
    calsum = hash_10to4_standard(UIDBUF);
    calCheckSum[0] = (uint8_t)((calsum >> 24) & 0xFF);
    calCheckSum[1] = (uint8_t)((calsum >> 16) & 0xFF);
    calCheckSum[2] = (uint8_t)((calsum >> 8) & 0xFF);
    calCheckSum[3] = (uint8_t)(calsum & 0xFF);
    
    for(i = 0; i < 4; i++)
    {
        if(calCheckSum[i] != ReadUidCheckSum[2 + i])
        {
            flag_check_err = 1;
            break;
        }
    }
    if(flag_check_err == 1)
    {
        check_sw5();
        Backlinght_Control_Init_HARDV4(127);
        SetZuobiao(10, 400 + 40);
        lcd_printf_new("Please check the application permissions?");
        sysprintf("----开始初始化USBD----\r\n");
        sysInstallISR(HIGH_LEVEL_SENSITIVE|IRQ_LEVEL_1, USBD_IRQn, (PVOID)USBD_IRQHandler);
        /* enable CPSR I bit */
        sysSetLocalInterrupt(ENABLE_IRQ);
        sysEnableInterrupt(USBD_IRQn);

        USBD_Open(&gsInfo, VCOM_ClassRequest, NULL);
        
        /* Endpoint configuration */
        VCOM_Init();
        //开始传输
        sysprintf("----USBD_Start----\r\n");
        while(1) {
            if (USBD_IS_ATTACHED()) {
                USBD_Start();
                sysprintf("----USBD_Start----\r\n");
                break;
            }
        }
        sysprintf("----开始传输----\r\n");
        while(1) {
            vcom_rx_data();
        }        
    }
}

void vcom_tx_NG(void);
void vcom_rx_data(void)
{
    uint8_t rlen = 0;
    uint8_t i = 0;
    uint8_t adr = 0;
    uint32_t keyval = 0;
    uint8_t Read_CheckSum[6] = {0};
    if(gi8BulkOutReady)
    {
        gi8BulkOutReady = 0;
        if(gUsbRxBuf[0] == '(' && gUsbRxBuf[1] == 'R' && gUsbRxBuf[2] == ')')
        {
            vcom_tx_data(tx_buff, 3);
            for(rlen = 0; rlen < 24; rlen++) gUsbRxBuf[rlen] = 0;
        }
        switch(rstep)
        {
            case 0:
                if(gUsbRxBuf[0] == '(' && gUsbRxBuf[1] == 'T')
                {
                    if(flag_check)
                    {
                        tx_buff[0] = '(';
                        tx_buff[1] = 'A';
                        tx_buff[2] = 'R';
                        tx_buff[3] = 'L';
                        tx_buff[4] = ')';
                        vcom_tx_data(tx_buff, 5);
                        break;
                    }
                    rlen = DecAscii_To_Decimal(&gUsbRxBuf[2], 1);
                    if(gUsbRxBuf[2+rlen+1] == ')')
                    {
                        MaNum = DecAscii_To_Decimal(&gUsbRxBuf[3], rlen);
                        UIDBUF[8] = (MaNum >> 8) & 0xFF;
                        UIDBUF[9] = MaNum & 0xFF;
                        Write_CheckSum[0] = UIDBUF[8];
                        Write_CheckSum[1] = UIDBUF[9];
                        for(rlen = 0; rlen < 24; rlen++) gUsbRxBuf[rlen] = 0;
                        
                        tx_buff[adr] = '(';
                        adr++;
                        tx_buff[adr] = 'R';
                        adr++;
                        tx_buff[adr] = '1';
                        adr++;
                        tx_buff[adr] = '6';
                        adr++;
                        for(rlen = 0; rlen < 8; rlen++)
                        {
                            tx_buff[adr] = HexToAscii((UIDBUF[rlen]>>4) & 0x0F);
                            adr++;
                            tx_buff[adr] = HexToAscii(UIDBUF[rlen] & 0x0F);
                            adr++;
                        }/*
                        tx_buff[adr] = ',';
                        adr++;
                        for(rlen = 0; rlen < 4; rlen++)
                        {
                            tx_buff[adr] = HexToAscii((Write_CheckSum[rlen]>>4) & 0x0F);
                            adr++;
                            tx_buff[adr] = HexToAscii(Write_CheckSum[rlen] & 0x0F);
                            adr++;
                        }*/
                        tx_buff[adr] = ')';
                        adr++;
                        vcom_tx_data(tx_buff, adr);
                        rstep = 1;
                    } 
                    else vcom_tx_NG();
                }
                else vcom_tx_NG();
                break;
                
            case 1:
                if(gUsbRxBuf[0] == '(' && gUsbRxBuf[1] == 'C' && gUsbRxBuf[7] == ')')
                {
                    rlen = gUsbRxBuf[2];
                    R_CheckSum[0] = gUsbRxBuf[3];
                    R_CheckSum[1] = gUsbRxBuf[4];
                    R_CheckSum[2] = gUsbRxBuf[5];
                    R_CheckSum[3] = gUsbRxBuf[6];
                    keyval = hash_10to4_standard(UIDBUF);
                    Write_CheckSum[2] = (uint8_t)((keyval >> 24) & 0xFF);
                    Write_CheckSum[3] = (uint8_t)((keyval >> 16) & 0xFF);
                    Write_CheckSum[4] = (uint8_t)((keyval >> 8) & 0xFF);
                    Write_CheckSum[5] = (uint8_t)(keyval & 0xFF);
                    for(i = 0; i < 24; i++) gUsbRxBuf[i] = 0;
                    if(rlen == 4)
                    {
                        for(i = 0; i < 4; i++)
                        {
                            if(R_CheckSum[i] != Write_CheckSum[2 + i])
                            {
                                rstep = 0xFF;
                            }
                        }

                        if(rstep == 0xFF)
                        {
                            rstep = 0;
                            vcom_tx_NG();
                        }
                        else
                        {
                            SpiFlash_Write_CheckSum(Write_CheckSum, 6);
                            delay_ms(10);
                            SpiFlash_Read_CheckSum(Read_CheckSum, 6);
                            for(i = 0; i < 6; i++)
                            {
                                if(Read_CheckSum[i] != Write_CheckSum[i])
                                {
                                    rstep = 0xFF;
                                }
                            }
                            if(rstep == 0xFF)
                            {
                                rstep = 0;
                                vcom_tx_NG();
                            }
                            else
                            {
                                rstep = 0;
                                flag_check = 1;
                                tx_buff[0] = '(';
                                tx_buff[1] = 'O';
                                tx_buff[2] = 'K';
                                tx_buff[3] = ')';
                                vcom_tx_data(tx_buff, 4);
                                SetZuobiao(10, 400 + 40);
                                lcd_printf_new("Application permissions validation successful,Please power on again.");
                            }
                        }
                    }
                    else
                    {
                        rstep = 0;
                        vcom_tx_NG();
                    }
                }
                else 
                {
                    rstep = 0;
                    vcom_tx_NG();
                }
                break;
                
            default:
                break;
        }
        
    }
}

void vcom_tx_NG(void)
{
    tx_buff[0] = '(';
    tx_buff[1] = 'N';
    tx_buff[2] = 'G';
    tx_buff[3] = ')';
    vcom_tx_data(tx_buff, 4);
}

void USBD_ForceDeviceMode(void)
{
    uint32_t reg;

    /*
     * 解除 SYS 保护寄存器写保护
     * SYS_MISCFCR 和 SYS_AHBIPRST 都属于保护寄存器
     */
    outpw(REG_SYS_REGWPCTL, 0x59);
    outpw(REG_SYS_REGWPCTL, 0x16);
    outpw(REG_SYS_REGWPCTL, 0x88);

    /*
     * USBID = 0
     * 0：USB Device
     * 1：USB Host
     */
    reg = inpw(REG_SYS_PWRON);
    reg &= ~(1UL << 16);
    outpw(REG_SYS_PWRON, reg);

    /*
     * USRHDSEN = 1
     * 使用 SYS_PWRON[16] 决定 USB 工作模式
     */
    reg = inpw(REG_SYS_MISCFCR);
    reg |= (1UL << 11);
    outpw(REG_SYS_MISCFCR, reg);

    /*
     * 重新复位 USB Device 控制器
     * SYS_AHBIPRST[19]：USBD Reset
     */
    reg = inpw(REG_SYS_AHBIPRST);

    outpw(REG_SYS_AHBIPRST, reg | (1UL << 19));
    delay_ms(2);

    outpw(REG_SYS_AHBIPRST, reg & ~(1UL << 19));
    delay_ms(10);

    /* 恢复寄存器写保护 */
    outpw(REG_SYS_REGWPCTL, 0x00);
}

void sysprintf_USB_STATUS(void)
{
    sysprintf("\r\n========== USB STATUS ==========\r\n");

    sysprintf("SYS_PWRON    = %08X\r\n",
              inpw(REG_SYS_PWRON));

    sysprintf("SYS_MISCFCR  = %08X\r\n",
              inpw(REG_SYS_MISCFCR));

    sysprintf("SYS_MISCISR  = %08X\r\n",
              inpw(REG_SYS_MISCISR));

    sysprintf("SYS_AHBIPRST = %08X\r\n",
              inpw(REG_SYS_AHBIPRST));

    sysprintf("CLK_HCLKEN   = %08X\r\n",
              inpw(REG_CLK_HCLKEN));

    sysprintf("EPMPS        = %08X\r\n",
            USBD->EP[EPA].EPMPS);
}

/* 0x00 ~ 0x0F => '0' ~ 'F' */
unsigned char HexToAscii(unsigned char hex)
{
	unsigned char i;
	hex = hex & 0x0F;
	if (hex < 0x0A)
		i = hex | 0x30;
	else
		i = hex + 0x37;
	return i;
}
    
/**
 * @brief  10字节输入 → 4字节输出 快速不可逆哈希（标准版）
 * @param  in  输入10字节数据（固定长度10）
 * @return 32位哈希结果（等价4字节）
 * @note   手动拼接字节，与平台大小端无关，无循环无查表
 */
uint32_t hash_10to4_standard(const uint8_t in[10])
{
    const uint32_t c1 = 0xcc9e2d51u;
    const uint32_t c2 = 0x1b873593u;
    uint32_t h = 0x9E3779B9u; // 初始种子，可根据需求自定义

    // 处理第1个4字节块
    uint32_t k1 = ((uint32_t)in[0] << 24) | ((uint32_t)in[1] << 16) |
                  ((uint32_t)in[2] << 8)  | in[3];
    k1 *= c1;
    k1 = (k1 << 15) | (k1 >> 17); // 循环左移15位
    k1 *= c2;
    h ^= k1;
    h = (h << 13) | (h >> 19);
    h = h * 5 + 0xe6546b64u;

    // 处理第2个4字节块
    uint32_t k2 = ((uint32_t)in[4] << 24) | ((uint32_t)in[5] << 16) |
                  ((uint32_t)in[6] << 8)  | in[7];
    k2 *= c1;
    k2 = (k2 << 15) | (k2 >> 17);
    k2 *= c2;
    h ^= k2;
    h = (h << 13) | (h >> 19);
    h = h * 5 + 0xe6546b64u;

    // 处理剩余2字节尾数据
    uint32_t tail = ((uint32_t)in[8] << 8) | in[9];
    tail *= c1;
    tail = (tail << 15) | (tail >> 17);
    tail *= c2;
    h ^= tail;

    // 最终扩散混合
    h ^= 10; // 掺入输入长度，增强区分度
    h ^= h >> 16;
    h *= 0x85ebca6bu;
    h ^= h >> 13;
    h *= 0xc2b2ae35u;
    h ^= h >> 16;

    return h;
}
#endif