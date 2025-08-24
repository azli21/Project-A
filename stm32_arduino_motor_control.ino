/**
 * @file stm32_arduino_motor_control.ino
 * @author Jules
 * @date 24 August 2024
 *
 * @brief Controls a BLDC drone motor with an ESC using an STM32F405 board
 *        programmed with the Arduino IDE.
 *
 * @details This sketch demonstrates how to generate a precise 50Hz PWM signal
 * for an ESC without using the standard Arduino Servo library. It directly
 * configures one of the STM32's hardware timers (TIM2) for this purpose.
 *
 * This approach is necessary for ESCs, which require a more specific PWM
 * frequency (50Hz) and pulse width range (typically 1000-2000 microseconds)
 * than what the standard Arduino `analogWrite()` function provides.
 *
 * HARDWARE SETUP:
 * - STM32F405-based board (e.g., a "Black Pill" or Nucleo board)
 * - ESC (Electronic Speed Controller)
 * - BLDC Motor
 * - The ESC Signal Pin should be connected to STM32 Pin PA0.
 *
 * COMMUNICATION:
 * - The STM32 will listen for motor speed commands over the USB Serial port.
 * - Send a single byte (0-255) to control the speed.
 *   - 0 = motor off (1000us pulse)
 *   - 255 = motor full speed (2000us pulse)
 *
 * TIMER CONFIGURATION (TIM2):
 * - The STM32's system clock is assumed to be running at a high frequency (e.g., 84MHz or 168MHz).
 *   The Arduino Core for STM32 handles this clock setup.
 * - We configure TIM2 to have a 1MHz counter clock. This gives us 1-microsecond precision.
 * - The timer's "overflow" or "period" is set to 20,000. This means it counts from 0 to 19999
 *   at 1MHz, which takes exactly 20,000 microseconds (20ms), giving us our 50Hz frequency.
 * - The pulse width is then set by writing a value between 1000 and 2000 to the timer's
 *   compare register.
 */

// Include the STM32-specific hardware timer library.
#include <HardwareTimer.h>

// --- Configuration ---
// Define the pin for the ESC signal. On many STM32F4 boards, PA0 is a
// hardware timer pin (TIM2_CH1 or TIM5_CH1).
const int escPin = PA0;

// Define the pulse widths for min and max throttle in microseconds.
const int MIN_PULSE_WIDTH = 1000; // 1ms
const int MAX_PULSE_WIDTH = 2000; // 2ms

// Create a pointer for our timer object.
HardwareTimer *escTimer;


void setup() {
  // Start serial communication for debugging and receiving commands.
  Serial.begin(115200);
  while (!Serial) {
    ; // Wait for serial port to connect.
  }
  Serial.println("STM32 ESC Controller Initialized");

  // Find the correct timer for the specified pin.
  // This is a robust way to ensure the correct timer is used.
  TIM_TypeDef *timerInstance = (TIM_TypeDef *)pinmap_peripheral(digitalPinToPinName(escPin), PinMap_PWM);
  if (timerInstance == nullptr) {
    Serial.println("Error: No timer found for this pin.");
    Serial.println("Please choose a hardware PWM pin.");
    while (1); // Halt execution
  }

  // Instantiate the HardwareTimer object.
  escTimer = new HardwareTimer(timerInstance);

  // Configure the PWM signal
  // - escPin: The pin to output the signal on.
  // - 50: The frequency in Hz.
  // - 10: The duty cycle in percentage (initial value, will be changed).
  // The function returns the channel number, which we use to set the pulse width.
  uint32_t channel = escTimer->setMode(escPin, TIMER_PWM);

  // Get the timer's clock frequency and calculate the prescaler and overflow
  // values for microsecond-level control.
  uint32_t timerClock = escTimer->getTimerClkFreq();

  // Set prescaler to get a 1MHz (1us) counter clock.
  uint32_t prescaler = (timerClock / 1000000) - 1;
  escTimer->setPrescaleFactor(prescaler);

  // Set the overflow period to 20000 to get a 50Hz frequency (20000us = 20ms).
  uint32_t overflow = 20000 - 1;
  escTimer->setOverflow(overflow);

  // Set the initial pulse width to the minimum (motor off).
  escTimer->setCaptureCompare(channel, MIN_PULSE_WIDTH);

  // Start the timer.
  escTimer->resume();

  Serial.println("Timer configured for 50Hz PWM.");
  Serial.print("Min Pulse: "); Serial.println(MIN_PULSE_WIDTH);
  Serial.print("Max Pulse: "); Serial.println(MAX_PULSE_WIDTH);


  /****************************************************************************
   * IMPORTANT: ESC Calibration Sequence
   * To calibrate, you must:
   * 1. UNCOMMENT the code block below.
   * 2. REMOVE the propeller from the motor.
   * 3. Upload the code and open the Serial Monitor.
   * 4. Wait for the message "CALIBRATION: Set max throttle...".
   * 5. Connect the main battery to the ESC. It should beep.
   * 6. Wait a few seconds. The code will set the minimum throttle.
   * 7. The ESC should beep again, confirming it is calibrated and armed.
   * 8. RE-COMMENT the block and upload the code again for normal operation.
   ****************************************************************************/

  /*
  // --- BEGIN ESC Calibration ---
  Serial.println("CALIBRATION: Set max throttle (2000us)...");
  escTimer->setCaptureCompare(channel, MAX_PULSE_WIDTH);
  delay(4000); // Wait for you to power the ESC

  Serial.println("CALIBRATION: Set min throttle (1000us)...");
  escTimer->setCaptureCompare(channel, MIN_PULSE_WIDTH);
  delay(4000); // Wait for ESC to confirm
  Serial.println("CALIBRATION: Complete.");
  // --- END ESC Calibration ---
  */

  Serial.println("Enter a value (0-255) to set motor speed.");
}


void loop() {
  // Check if there is data available to read from the serial port.
  if (Serial.available() > 0) {
    // Read the incoming byte.
    int serialValue = Serial.read();

    // Ensure the value is within the expected 0-255 range.
    if (serialValue >= 0 && serialValue <= 255) {
      // Map the 0-255 input value to the 1000-2000us pulse width range.
      int pulseWidth = map(serialValue, 0, 255, MIN_PULSE_WIDTH, MAX_PULSE_WIDTH);

      // Update the timer's compare register to set the new pulse width.
      // Note: We need the channel number from the setup() function.
      // A more advanced implementation might make the channel a global variable.
      uint32_t channel = escTimer->getChannel(escPin);
      escTimer->setCaptureCompare(channel, pulseWidth);

      Serial.print("Received: ");
      Serial.print(serialValue);
      Serial.print(" -> Mapped Pulse Width: ");
      Serial.println(pulseWidth);
    }
  }
}
