#include <driver/gpio.h>
#include <esp_sleep.h>
#include "state.h"
#include "radio_sleep.h"
#include "control.h"
#include "display.h"
#include "input.h"
#include "net.h"
#include "storage.h"
#include "radio.h"
#include "web_radio.h"

const bool HAS_TOUCH_IRQ = PIN_TOUCH_IRQ != 255;
#ifdef BOARD_ORIGINAL
const bool IS_SWITCH_POLLED = true;  // it rests at mid supply: no logic level to wake on
#else
const bool IS_SWITCH_POLLED = false;
#endif
const uint32_t POLL_MS = 100;          // wake period where an input has no wake line: a tap lasts about this
#ifdef UI_TEST
const uint32_t TEST_WAKE_MS = 10000;   // the serial hook cannot touch the panel
#endif

// PENIRQ is low while the panel is touched: the XPT2046 library ends each reading with the interrupt enabled
static bool isPanelTouched() {
  if (HAS_TOUCH_IRQ) return digitalRead(PIN_TOUCH_IRQ) == LOW;
  uint16_t x, y;
  return g_touch.getTouch(&x, &y);
}

// Waits until the touch and the switch are let go and the encoder rests. False: something stayed active.
static bool waitForInputsAtRest() {
  const uint32_t REST_MS = 100, GIVE_UP_MS = 5000;
  int lines = -1;
  for (uint32_t startMs = millis(), restMs = startMs; millis() - startMs < GIVE_UP_MS; delay(2)) {
    int now = digitalRead(PIN_ENCODER_A) << 1 | digitalRead(PIN_ENCODER_B);
    if (now != lines or isPanelTouched() or isEncoderPressed()) restMs = millis();
    lines = now;
    if (millis() - restMs >= REST_MS) return true;
  }
  return false;
}

// The wake is level triggered and takes over the pin's interrupt type: the interrupt is off until disarm()
static void arm(int pin, bool isHighLevel) {
  gpio_intr_disable(gpio_num_t(pin));
  gpio_wakeup_enable(gpio_num_t(pin), isHighLevel ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL);
}

static void disarm(int pin, gpio_int_type_t interruptType) {
  gpio_wakeup_disable(gpio_num_t(pin));
  gpio_set_intr_type(gpio_num_t(pin), interruptType);
  gpio_intr_enable(gpio_num_t(pin));
}

// Every pin keeps its running configuration, and GPIO16/17 (radio reset or encoder) keep their supply
static void keepPinsPowered() {
  const int pins[] = {PIN_BACKLIGHT, PIN_SI4735_RESET, PIN_I2C_SDA, PIN_I2C_SCL, PIN_BEEPER, TFT_CS, PIN_TOUCH_CS,
                      PIN_ENCODER_A, PIN_ENCODER_B, PIN_ENCODER_SWITCH, TFT_RST,
#ifdef PIN_AUDIO_MUTE
                      PIN_AUDIO_MUTE,
#endif
                      HAS_TOUCH_IRQ ? PIN_TOUCH_IRQ : PIN_TOUCH_CS};
  for (int pin : pins) if (pin >= 0) gpio_sleep_sel_dis(gpio_num_t(pin));
  static bool isSupplyKept;  // the request is counted: once
  if (!isSupplyKept) esp_sleep_pd_config(ESP_PD_DOMAIN_VDDSDIO, ESP_PD_OPTION_ON);
  isSupplyKept = true;
}

static void sleepUntilInput() {
  arm(PIN_ENCODER_A, !digitalRead(PIN_ENCODER_A));  // a detent may rest at either level
  arm(PIN_ENCODER_B, !digitalRead(PIN_ENCODER_B));
  if (!IS_SWITCH_POLLED) arm(PIN_ENCODER_SWITCH, false);
  if (HAS_TOUCH_IRQ) arm(PIN_TOUCH_IRQ, false);
  esp_sleep_enable_gpio_wakeup();
  if (!HAS_TOUCH_IRQ or IS_SWITCH_POLLED) esp_sleep_enable_timer_wakeup(POLL_MS * 1000ULL);
#ifdef UI_TEST
  else esp_sleep_enable_timer_wakeup(TEST_WAKE_MS * 1000ULL);
  uint32_t startMs = millis();
  Serial.println("SLEEP");
#endif
  Serial.flush();

  while (esp_light_sleep_start() == ESP_OK and esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER) {
    if (!HAS_TOUCH_IRQ and isPanelTouched()) break;
    if (IS_SWITCH_POLLED and isEncoderPressed()) break;
#ifdef UI_TEST
    if (millis() - startMs >= TEST_WAKE_MS - 500) break;
#endif
  }
#ifdef UI_TEST
  Serial.printf("WAKE cause=%d ms=%u\n", int(esp_sleep_get_wakeup_cause()), unsigned(millis() - startMs));
#endif
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
}

//=======================================================================================
void radioSleep() {
  //=======================================================================================
  // no popup or dialog in the frozen picture
  g_isVolumeAdjustActive = g_isSquelchAdjustActive = g_isSquelchButtonActive = false;
  g_isAttenuatorAdjustActive = g_isBrightnessAdjustActive = g_isBfoActive = false;
  refreshFrequency();

  bool isNetDown = false;
  for (uint32_t startMs = millis(); !(isNetDown = netSleep(true)) and millis() - startMs < 10000; delay(10))
    webPoll(WEB_REFUSE); // a request in progress must end before the server can stop

  saveSettings();
  rememberScreen();
  // the squelch cannot run while asleep: a closed one would leave the radio silent
  if (!g_isMuted) g_si4735.setAudioMute(g_muteCommandOff);
  publishShown();

  if (isNetDown and waitForInputsAtRest()) {
    displayHold(); // the frame is on the panel and the display task is off the SPI bus
    // PWM stops in light sleep: full brightness is a steady level, and no switching noise
    uint32_t duty = ledcRead(PIN_BACKLIGHT);
    ledcWrite(PIN_BACKLIGHT, 0);
    delay(2); // the new duty applies at the next PWM period
    keepPinsPowered();
    gpio_hold_en(gpio_num_t(PIN_BACKLIGHT));

    sleepUntilInput();

    gpio_hold_dis(gpio_num_t(PIN_BACKLIGHT));
    ledcWrite(PIN_BACKLIGHT, duty);
    waitForInputsAtRest(); // the touch, click or detent that woke it does nothing else
    disarm(PIN_ENCODER_A, GPIO_INTR_ANYEDGE);
    disarm(PIN_ENCODER_B, GPIO_INTR_ANYEDGE);
    if (!IS_SWITCH_POLLED) disarm(PIN_ENCODER_SWITCH, GPIO_INTR_DISABLE);
    if (HAS_TOUCH_IRQ) disarm(PIN_TOUCH_IRQ, GPIO_INTR_NEGEDGE); // as XPT2046_Touchscreen attaches it
    g_encoderSteps = 0;
    g_encoderBoost = 0;
    ignoreTouchUntilReleased();
    displayRelease();
  } else errorBeep();

  netSleep(false);
  g_lastActivityMs = millis();
  g_lastBatteryUpdateMs = 0;
  publish();
}
