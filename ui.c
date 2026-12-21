//#############################################################################
// ui.c - terminal screens and the red status LED (see ui.h)
//
// The diagnostic screen is long, so it lives in its own file, ui_diag.c.
//#############################################################################

#include "driverlib.h"
#include "device.h"
#include "ui.h"
#include "serial.h"
#include "settings.h"
#include "diag.h"

// The LaunchPad LEDs are active-low: writing 0 turns the LED ON.
#define LED_ON              0U
#define LED_OFF             1U

// Red LED blink times: half a period, in milliseconds.
#define BLINK_SLOW_HALF_MS  500UL       // IDLE: 1 flash per second
#define BLINK_FAST_HALF_MS  125UL       // CONFIG: 4 flashes per second

// Log lines printed per pass of the main loop.
#define LOG_LINES_PER_PASS  8U

static uint16_t s_ledLevel;         // last level written to the red LED
static bool     s_logPrinting;      // a log print is in progress
static uint16_t s_logNext;          // next log line to print
static uint16_t s_logLength;

// Ui_printSettings - "Triangle, 75 %, Fast"
void Ui_printSettings(const Settings *s)
{
    Serial_print(Settings_profileName(s->profile));
    Serial_print(", ");
    Serial_printU32((uint32_t)s->dutyPercent);
    Serial_print(" %, ");
    Serial_print(Settings_rateName(s->rate));
}

static void showIdle(void)
{
    Serial_printLine("[IDLE] Light off.");
    Serial_printLine(" c or button = configure");
}

// showConfigLine - one setting line, with a marker if it is picked.
static void showConfigLine(const char *label, bool picked)
{
    Serial_print(label);
    if(picked)
    {
        Serial_print("   <--");
    }
    Serial_newLine();
}

static void showConfig(void)
{
    const Settings *s    = Fsm_getEditSettings();
    ConfigItem      item = Fsm_getSelectedItem();

    Serial_printLine("[CONFIG] Choose the pattern.");
    if(Fsm_isLightOn())
    {
        Serial_printLine(" (The old pattern keeps playing until you press g.)");
    }

    Serial_print(" A Profile : ");
    showConfigLine(Settings_profileName(s->profile), item == ITEM_PROFILE);

    Serial_print(" B Duty    : ");
    Serial_printU32((uint32_t)s->dutyPercent);
    showConfigLine(" %", item == ITEM_DUTY);

    Serial_print(" C Rate    : ");
    showConfigLine(Settings_rateName(s->rate), item == ITEM_RATE);

    Serial_printLine(" a b c = pick   + - = change   g or button = go");
    Serial_printLine(" x or long press = stop");
}

static void showRun(void)
{
    Serial_print("[RUN] ");
    Ui_printSettings(Fsm_getActiveSettings());
    Serial_newLine();
    Serial_printLine(" d or button = diagnostics   c = change settings");
    Serial_printLine(" x or long press = stop");
}

static void showFault(void)
{
    Serial_print("[FAULT] Light forced off. Code ");
    Serial_printU32((uint32_t)Fsm_getFaultCode());

    switch(Fsm_getFaultCode())
    {
        case FAULT_QUEUE_OVERFLOW:
            Serial_printLine(" (event queue was full)");
            break;

        case FAULT_BAD_SETTINGS:
            Serial_printLine(" (settings not valid)");
            break;

        case FAULT_BAD_STATE:
            Serial_printLine(" (unknown state)");
            break;

        case FAULT_TEST:
            Serial_printLine(" (test fault)");
            break;

        case FAULT_OUTPUT_CHECK:
            Serial_printLine(" (self-check: light not as asked)");
            break;

        default:
            Serial_newLine();
            break;
    }

    Serial_printLine(" x or long press = acknowledge");
}

void Ui_init(void)
{
    // Red LED (GPIO34 on the LaunchPad): a plain output pin.
    GPIO_setPinConfig(DEVICE_GPIO_CFG_LED2);
    GPIO_setPadConfig(DEVICE_GPIO_PIN_LED2, GPIO_PIN_TYPE_STD);
    GPIO_writePin(DEVICE_GPIO_PIN_LED2, LED_OFF);
    GPIO_setDirectionMode(DEVICE_GPIO_PIN_LED2, GPIO_DIR_MODE_OUT);

    s_ledLevel    = LED_OFF;
    s_logPrinting = false;
    s_logNext     = 0U;
    s_logLength   = 0U;

    Serial_newLine();
    Serial_printLine("=== Machine status beacon ===");
}

void Ui_showState(State state)
{
    // A new screen ends any log print that was still running.
    s_logPrinting = false;
    Ui_stopDiag();

    Serial_newLine();

    switch(state)
    {
        case STATE_IDLE:
            showIdle();
            break;

        case STATE_CONFIG:
            showConfig();
            break;

        case STATE_RUN:
            showRun();
            break;

        case STATE_DIAG:
            Ui_showDiag();
            break;

        case STATE_FAULT:
        default:
            showFault();
            break;
    }
}

void Ui_note(const char *text)
{
    Serial_print(" > ");
    Serial_printLine(text);
}

void Ui_startLogPrint(void)
{
    s_logLength = Diag_getLogLength();
    s_logNext   = 0U;

    Serial_newLine();
    Serial_print("LOG: ");
    Ui_printSettings(Fsm_getActiveSettings());
    Serial_printLine(". Unit: PWM counts, 25000 = 100 %");
    Serial_printLine("step,asked,measured");

    s_logPrinting = true;
}

void Ui_service(State state, uint32_t nowMs)
{
    uint16_t level;
    uint16_t lines;
    uint16_t asked;
    uint16_t measured;

    // 1. Red status LED.
    switch(state)
    {
        case STATE_IDLE:
            level = (((nowMs / BLINK_SLOW_HALF_MS) & 1UL) == 0UL) ?
                    LED_ON : LED_OFF;
            break;

        case STATE_CONFIG:
            level = (((nowMs / BLINK_FAST_HALF_MS) & 1UL) == 0UL) ?
                    LED_ON : LED_OFF;
            break;

        case STATE_FAULT:
            level = LED_ON;
            break;

        case STATE_RUN:
        case STATE_DIAG:
        default:
            level = LED_OFF;
            break;
    }

    if(level != s_ledLevel)
    {
        GPIO_writePin(DEVICE_GPIO_PIN_LED2, level);
        s_ledLevel = level;
    }

    // 2. The next part of a DIAG screen, if one is being printed. One job
    //    per pass, so the main loop is never blocked for long.
    if(Ui_serviceDiag())
    {
        return;
    }

    // 3. The next few lines of the log, if one is being printed.
    if(s_logPrinting)
    {
        lines = 0U;

        while((s_logNext < s_logLength) && (lines < LOG_LINES_PER_PASS))
        {
            Diag_getLogEntry(s_logNext, &asked, &measured);

            Serial_printU32((uint32_t)s_logNext);
            Serial_putChar(',');
            Serial_printU32((uint32_t)asked);
            Serial_putChar(',');
            Serial_printU32((uint32_t)measured);
            Serial_newLine();

            s_logNext++;
            lines++;
        }

        if(s_logNext >= s_logLength)
        {
            s_logPrinting = false;
            Serial_printLine("end of log");
        }
    }
}

// End of file
