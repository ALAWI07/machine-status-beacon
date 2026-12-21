//#############################################################################
// fsm.c - the state machine (see fsm.h)
//
// Shape of the code: one small function per state. Each one looks at the
// event and either ignores it, changes a setting, or asks for a new state.
// All state changes go through changeState(), so there is one place that
// counts them and shows the new screen.
//#############################################################################

#include "fsm.h"
#include "pattern.h"
#include "pwm_out.h"
#include "button.h"
#include "tick.h"
#include "diag.h"
#include "ui.h"
#include "selfcheck.h"
#include "power.h"

// Module data. Only the main loop runs this code, so nothing here is
// shared with an interrupt.
static State      s_state;
static Settings   s_active;         // settings the light is playing
static Settings   s_edit;           // working copy being edited in CONFIG
static ConfigItem s_selected;       // setting picked in CONFIG
static bool       s_lightOn;        // true while a pattern is playing
static FaultCode  s_faultCode;      // reason for the last fault
static uint16_t   s_faultCount;
static uint16_t   s_transitionCount;

// lightOff - the one way to make the output dark and safe.
static void lightOff(void)
{
    Pattern_stop();
    PwmOut_forceOff();
    PwmOut_setDutyCounts(0U);
    s_lightOn = false;
}

// changeState - the ONLY place where s_state is written.
static void changeState(State newState)
{
    // IDLE and FAULT are the safe states: the light is always off there.
    if((newState == STATE_IDLE) || (newState == STATE_FAULT))
    {
        lightOff();
    }

    s_state = newState;

    if(s_transitionCount < 0xFFFFU)
    {
        s_transitionCount++;
    }

    Ui_showState(newState);
}

// enterFault - T7: remember why, then go to FAULT.
static void enterFault(FaultCode code)
{
    s_faultCode = code;

    if(s_faultCount < 0xFFFFU)
    {
        s_faultCount++;
    }

    changeState(STATE_FAULT);
}

// applySettings - T2: make the edited settings the ones being played.
static void applySettings(void)
{
    if(!Pattern_load(&s_edit))
    {
        // The pattern code refused the settings. The screen only offers
        // valid values, so this should never happen. If it does, stop.
        enterFault(FAULT_BAD_SETTINGS);
    }
    else
    {
        s_active = s_edit;

        if(!s_lightOn)
        {
            // The light was off: start from the first step, then let the
            // PWM drive the pin.
            PwmOut_setDutyCounts(0U);
            Pattern_start();
            PwmOut_release();
            s_lightOn = true;
        }
        // If the light was already on, Pattern_load() has arranged for the
        // new table to take over at the end of the cycle. Nothing to do.

        changeState(STATE_RUN);
    }
}

// toLower - treat capital letters like small ones.
static char toLower(char key)
{
    if((key >= 'A') && (key <= 'Z'))
    {
        key = (char)(key - 'A' + 'a');
    }

    return key;
}

static void handleIdle(const Event *event, char key)
{
    if((event->id == EVT_BTN_SHORT) || (key == 'c'))
    {
        // T1: start editing from a copy of the current settings.
        s_edit     = s_active;
        s_selected = ITEM_PROFILE;
        changeState(STATE_CONFIG);
    }
}

static void handleConfig(const Event *event, char key)
{
    bool changed = false;

    if((event->id == EVT_BTN_SHORT) || (key == 'g'))
    {
        // T2: confirm.
        applySettings();
    }
    else if(key == 'a')
    {
        s_selected = ITEM_PROFILE;
        changed = true;
    }
    else if(key == 'b')
    {
        s_selected = ITEM_DUTY;
        changed = true;
    }
    else if(key == 'c')
    {
        s_selected = ITEM_RATE;
        changed = true;
    }
    else if((key == '+') || (key == '=') || (key == '-'))
    {
        // Step the picked setting up or down. ('=' is the '+' key without
        // Shift, so both are accepted.)
        bool up = (key != '-');

        if(s_selected == ITEM_PROFILE)
        {
            Settings_stepProfile(&s_edit, up);
        }
        else if(s_selected == ITEM_DUTY)
        {
            Settings_stepDuty(&s_edit, up);
        }
        else
        {
            Settings_stepRate(&s_edit, up);
        }
        changed = true;
    }
    else
    {
        // Other keys do nothing in this state.
    }

    if(changed)
    {
        Ui_showState(STATE_CONFIG);
    }
}

static void handleRun(const Event *event, char key)
{
    if((event->id == EVT_BTN_SHORT) || (key == 'd'))
    {
        // T3.
        changeState(STATE_DIAG);
    }
    else if(key == 'c')
    {
        // T6: change settings while the light keeps playing.
        s_edit     = s_active;
        s_selected = ITEM_PROFILE;
        changeState(STATE_CONFIG);
    }
    else
    {
        // Other events do nothing in this state.
    }
}

static void handleDiag(const Event *event, char key)
{
    if(event->id == EVT_BTN_SHORT)
    {
        // T4.
        changeState(STATE_IDLE);
    }
    else if(key == 'r')
    {
        // T5: back to RUN. The light was never stopped.
        changeState(STATE_RUN);
    }
    else if(key == 'd')
    {
        Ui_showState(STATE_DIAG);       // show fresh numbers
    }
    else if(key == 'z')
    {
        Diag_clear();
        Button_clearStats();
        Events_clearCounters();
        SelfCheck_clearStats();
        Power_clearStats();
        Ui_note("Numbers set to zero.");
    }
    else if(key == 's')
    {
        // CPU sleep on/off, to measure both (power.h).
        Power_toggle();
        Ui_note(Power_isOn() ? "CPU sleep ON." : "CPU sleep OFF.");
    }
    else if(key == 'l')
    {
        Diag_startLog();
        Ui_note("Recording one cycle...");
    }
    else if(event->id == EVT_LOG_DONE)
    {
        Ui_startLogPrint();
    }
    else
    {
        // Other events do nothing in this state.
    }
}

static void handleFault(const Event *event, char key)
{
    if((event->id == EVT_BTN_LONG) || (key == 'x'))
    {
        // T8: the operator has seen the fault.
        changeState(STATE_IDLE);
    }
}

void Fsm_init(void)
{
    Settings_setDefaults(&s_active);
    s_edit            = s_active;
    s_selected        = ITEM_PROFILE;
    s_faultCode       = FAULT_NONE;
    s_faultCount      = 0U;
    s_transitionCount = 0U;
    s_lightOn         = false;

    lightOff();
    s_state = STATE_IDLE;
    Ui_showState(STATE_IDLE);
}

void Fsm_handleEvent(const Event *event)
{
    char         key = '\0';
    Button_Stats button;

    if(event->id == EVT_KEY)
    {
        key = toLower((char)event->data);
    }

    // For a button event, note how long the system took to answer it.
    if((event->id == EVT_BTN_SHORT) || (event->id == EVT_BTN_LONG))
    {
        Button_getStats(&button);
        Diag_noteButtonResponse(Tick_getMs() - button.lastEdgeMs);
    }

    // First the events that mean the same thing in every state.
    if(event->id == EVT_FAULT)
    {
        // T7.
        enterFault((FaultCode)event->data);
    }
    else if(key == '!')
    {
        // T7 by the test key: time the safe-off, then go to FAULT.
        (void)Diag_runSafeOffTest();
        enterFault(FAULT_TEST);
    }
    else if((key == '#') &&
            ((s_state == STATE_RUN) || (s_state == STATE_DIAG)))
    {
        // Self-check test: break the output behind the state machine's back.
        // No state change here - the self-check must find it by itself.
        SelfCheck_breakOutputForTest();
        Ui_note("Test: output broken on purpose. The self-check should see it.");
    }
    else if(event->id == EVT_PATTERN_SWAPPED)
    {
        Ui_note("New settings are now playing.");
    }
    else if(key == '?')
    {
        Ui_showState(s_state);
    }
    else if(((event->id == EVT_BTN_LONG) || (key == 'x')) &&
            (s_state != STATE_FAULT))
    {
        // T9: stop. Works from every state except FAULT, where the same
        // input means "acknowledge" (T8, handled below).
        changeState(STATE_IDLE);
    }
    else
    {
        // Everything else depends on the state.
        switch(s_state)
        {
            case STATE_IDLE:
                handleIdle(event, key);
                break;

            case STATE_CONFIG:
                handleConfig(event, key);
                break;

            case STATE_RUN:
                handleRun(event, key);
                break;

            case STATE_DIAG:
                handleDiag(event, key);
                break;

            case STATE_FAULT:
                handleFault(event, key);
                break;

            default:
                // The state variable holds a value that is not a state.
                // Memory must have been damaged: go to the safe state.
                enterFault(FAULT_BAD_STATE);
                break;
        }
    }
}

void Fsm_raiseFault(FaultCode code)
{
    enterFault(code);
}

// Read-only views.
State Fsm_getState(void)
{
    return s_state;
}

const Settings *Fsm_getActiveSettings(void)
{
    return &s_active;
}

const Settings *Fsm_getEditSettings(void)
{
    return &s_edit;
}

ConfigItem Fsm_getSelectedItem(void)
{
    return s_selected;
}

bool Fsm_isLightOn(void)
{
    return s_lightOn;
}

FaultCode Fsm_getFaultCode(void)
{
    return s_faultCode;
}

uint16_t Fsm_getFaultCount(void)
{
    return s_faultCount;
}

uint16_t Fsm_getTransitionCount(void)
{
    return s_transitionCount;
}

// End of file
