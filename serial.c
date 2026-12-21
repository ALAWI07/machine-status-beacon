//#############################################################################
// serial.c - text in and out over SCI-A (see serial.h)
//
// Set up as in the TI C2000Ware example "sci_ex3_echoback", at 115200 baud.
// We write our own small print functions instead of using printf():
// printf() is large, and printing to the CCS console stops the CPU.
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "serial.h"

static uint16_t s_errorCount;

void Serial_init(void)
{
    // Receive pin. DEVICE_GPIO_PIN_SCIRXDA is GPIO43 on the LaunchPad. This
    // comes from device.h and needs the _LAUNCHXL_F28379D build symbol.
    GPIO_setMasterCore(DEVICE_GPIO_PIN_SCIRXDA, GPIO_CORE_CPU1);
    GPIO_setPinConfig(DEVICE_GPIO_CFG_SCIRXDA);
    GPIO_setDirectionMode(DEVICE_GPIO_PIN_SCIRXDA, GPIO_DIR_MODE_IN);
    GPIO_setPadConfig(DEVICE_GPIO_PIN_SCIRXDA, GPIO_PIN_TYPE_STD);
    GPIO_setQualificationMode(DEVICE_GPIO_PIN_SCIRXDA, GPIO_QUAL_ASYNC);

    // Transmit pin (GPIO42 on the LaunchPad).
    GPIO_setMasterCore(DEVICE_GPIO_PIN_SCITXDA, GPIO_CORE_CPU1);
    GPIO_setPinConfig(DEVICE_GPIO_CFG_SCITXDA);
    GPIO_setDirectionMode(DEVICE_GPIO_PIN_SCITXDA, GPIO_DIR_MODE_OUT);
    GPIO_setPadConfig(DEVICE_GPIO_PIN_SCITXDA, GPIO_PIN_TYPE_STD);
    GPIO_setQualificationMode(DEVICE_GPIO_PIN_SCITXDA, GPIO_QUAL_ASYNC);

    // 115200 baud, 8 data bits, 1 stop bit, no parity. Queues (FIFOs) on.
    SCI_performSoftwareReset(SCIA_BASE);
    SCI_setConfig(SCIA_BASE, DEVICE_LSPCLK_FREQ, SERIAL_BAUD,
                  (SCI_CONFIG_WLEN_8 | SCI_CONFIG_STOP_ONE |
                   SCI_CONFIG_PAR_NONE));
    SCI_resetChannels(SCIA_BASE);
    SCI_resetRxFIFO(SCIA_BASE);
    SCI_resetTxFIFO(SCIA_BASE);
    SCI_clearInterruptStatus(SCIA_BASE, SCI_INT_TXFF | SCI_INT_RXFF);
    SCI_enableFIFO(SCIA_BASE);
    SCI_enableModule(SCIA_BASE);
    SCI_performSoftwareReset(SCIA_BASE);

    s_errorCount = 0U;
}

bool Serial_getKey(char *key)
{
    bool gotKey = false;

    // If the receiver saw an error (noise, or the cable was pulled), it
    // stops until it is reset. Reset it and count the error.
    if((SCI_getRxStatus(SCIA_BASE) & SCI_RXSTATUS_ERROR) != 0U)
    {
        SCI_performSoftwareReset(SCIA_BASE);
        SCI_resetRxFIFO(SCIA_BASE);
        if(s_errorCount < 0xFFFFU)
        {
            s_errorCount++;
        }
    }
    else if(SCI_getRxFIFOStatus(SCIA_BASE) != SCI_FIFO_RX0)
    {
        // At least one character is waiting: take it. Keep the low 8 bits
        // (on this chip a "char" has 16 bits).
        *key = (char)(SCI_readCharNonBlocking(SCIA_BASE) & 0x00FFU);
        gotKey = true;
    }
    else
    {
        // Nothing waiting.
    }

    return gotKey;
}

void Serial_putChar(char c)
{
    // Waits while the 16-character send queue is full.
    SCI_writeCharBlockingFIFO(SCIA_BASE, (uint16_t)c);
}

void Serial_print(const char *text)
{
    while(*text != '\0')
    {
        Serial_putChar(*text);
        text++;
    }
}

// Serial_newLine - terminals want "carriage return" then "line feed".
void Serial_newLine(void)
{
    Serial_putChar('\r');
    Serial_putChar('\n');
}

void Serial_printLine(const char *text)
{
    Serial_print(text);
    Serial_newLine();
}

// Serial_printU32 - print a whole number.
void Serial_printU32(uint32_t value)
{
    Serial_printFixed(value, 0U);
}

// Serial_printFixed - print a number with a decimal point placed
// "decimals" digits from the right. No floating point is used.
//   value 20004, decimals 1  ->  "2000.4"
//   value 5,     decimals 3  ->  "0.005"
void Serial_printFixed(uint32_t value, uint16_t decimals)
{
    char     digits[10];        // a 32-bit number has at most 10 digits
    uint16_t count = 0U;
    uint16_t i;

    // Peel off the digits, last digit first.
    do
    {
        digits[count] = (char)('0' + (char)(value % 10UL));
        value /= 10UL;
        count++;
    } while((value != 0UL) && (count < 10U));

    // Add leading zeros so there is at least one digit before the point.
    while((count <= decimals) && (count < 10U))
    {
        digits[count] = '0';
        count++;
    }

    // Print them in the right order, with the point in its place.
    for(i = count; i > 0U; i--)
    {
        Serial_putChar(digits[i - 1U]);
        if((decimals != 0U) && ((i - 1U) == decimals))
        {
            Serial_putChar('.');
        }
    }
}

uint16_t Serial_getErrorCount(void)
{
    return s_errorCount;
}

// End of file
