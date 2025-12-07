/**
 * Adam Camarillo
 * SER-456
 * Final Project
 * V2 - 12/3/25
 */

#include <avr/io.h>      
#include <util/delay.h>
#include <USART.h>
#include <util/setbaud.h>
#include <avr/interrupt.h>
#include <stdlib.h>
#include <lcd2.h>
#include <avr/eeprom.h>
#include <string.h>

/*
Notes:
    - Moisture sensor is on ADC0'
        PIN = PC0

    - RGB LED:
        Red = PD5 (OC0B)
        Green = PB3 (OC2A)
        Blue = PD3 (OC2B)
    
    - Standard LEDs:
        Red = PB1
        Yellow = PB2
        Green = PD7
    
    - Ultrasonic Sensor
        TRIG = PD4 (a digital pin)
        ECHO = PD2 (use interrupt 0 for timing)
        Uses timer1 for timing

    - Motor Pump
        ON pin: PB0
        Set low to turn on (many relays are LOW-trigger)

    - LCD Screen
        RS = PB4
        E = PB5
        D4-D7 = PC2, PC3, PC4, PC5
        RW = GND
        V0 = 10k Potentiometer middle pin
        A = 5V
        K = GND
*/

// Definitions 
#define CONTAINER_SIZE 22 // in centimeters
#define BUFF_SIZE 6
#define EE_THRESHOLD_ADDR ((uint8_t*)0)
#define EE_PUMPTIME_ADDR  ((uint8_t*)1)
// calibrated values
#define MOIST_WET 319
#define MOIST_DRY 695



// Globals
int moist_buffer[BUFF_SIZE] = {0}; 
volatile int echo_duration = 0; // duration of the echo
volatile int echo_state = 0; // the state of the echo, 0 = waiting, 1 = counting
uint8_t moisture_threshold;
uint8_t pump_time;

/**
 * Initialize EEPROM
 */
void init_eeprom() {
    // Read current EEPROM values
    uint8_t threshold = eeprom_read_byte(EE_THRESHOLD_ADDR);
    uint8_t pump_t = eeprom_read_byte(EE_PUMPTIME_ADDR);

    // If EEPROM is blank or corrupted, initialize
    if (threshold == 0xFF || threshold > 100) {
        threshold = 30;   // safe default moisture percent
        eeprom_update_byte(EE_THRESHOLD_ADDR, threshold);
    }

    // Pump time stored in tenths of seconds (max ~6 seconds)
    if (pump_t == 0xFF || pump_t > 60) {
        pump_t = 10;   // 1.0 second default
        eeprom_update_byte(EE_PUMPTIME_ADDR, pump_t);
    }

    moisture_threshold = threshold;
    pump_time = pump_t;
}

/**
 * Initialize timer 1 for interrupt 0
 */
void init_timer1() {
    TCCR1A = 0; // Normal mode
    TCCR1B = (1 << CS10); // sets a prescaler of 1 for 1 microsecond
    TCNT1 = 0; // Strat counting from 0;
}

/**
 * Initialize all pins
 */
void init_pins() {
    // Set pins to out put for PWM use (For the RGB LED)
    DDRB |= (1 << PB3);
    DDRD |= ((1 << PD3) | (1 << PD5));

    // Set pins to output for Red, Yellow and Green LEDS
    DDRB |= ((1 << PB1) | (1 << PB2)); // red and yellow
    DDRD |= (1 << PD7); // green

    // Set PD4 as an output for the ultrasonic sensor
    DDRD |= (1 << PD4);

    // Set PD2 as input for interrupts
    DDRD &= ~(1 << PD2);

    // Set PB0 as output for the motor pump 
    DDRB |= (1 << PB0);
    PORTB |= (1 << PB0); // turn off pump
}

/**
 * Initialize ADC
 */
void init_ADC() {
    // Enable the ADC
    ADCSRA |= (1 << ADEN);

    //ADMUX |= (1 << ADLAR) | (1 << REFS0); // Reference for AVcc
    ADMUX |= (1 << REFS0);
    // Set prescalar to /128 (111)
    ADCSRA |= ((1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0));

    // ADSC starts the conversion on ADCSRA
    // ADMUX is used to select the ADC being sampled (MUX3-MUX2-MUX1-MUX0)
    ADMUX &= ~((1 << MUX3) | (1 << MUX2) | (1 << MUX1) | (1 << MUX0));
}

/**
 * Initialize PWM
 */
void init_PWM() {
    //intialize to 0 first
    TCCR0A = 0;
    TCCR0B = 0;
    TCCR2A = 0;
    TCCR2B = 0;

    ///////////////// Timer 0 //////////////////////////////
    // Set Fast PWM
    TCCR0A |= (1 << WGM00) | (1 << WGM01);
    // Set clear on compare match for both pins (1010)
    TCCR0A |= (1 << COM0A1) | (1 << COM0B1);
    // Set clock prescaler to clk/8 (CS02-CS01-CS00 : 010)
    TCCR0B |= (1 << CS01);

    ///////////////// Timer 2 //////////////////////////////
    // Set Fast PWM
    TCCR2A |= (1 << WGM20) | (1 << WGM21);
    // Set clear on compare match for both pins (1010)
    TCCR2A |= (1 << COM2A1) | (1 << COM2B1);
    // Set clock prescaler to clk/8 (CS22-CS21-CS20 : 010)
    TCCR2B |= (1 << CS21);

    // LED (rgb)
    OCR0B = 0;
    OCR2A = 0;
    OCR2B = 0;
}

/**
 * Initialize UART
 */
void init_UART() {
    // Set up BAUD
    UBRR0H = UBRRH_VALUE;
    UBRR0L = UBRRL_VALUE;

    #if USE_2X
    UCSR0A |= (1 << U2X0);
    #else
    UCSR0A &= ~(1 << U2X0);
    #endif

    // Enable Transmit and recieve 
    UCSR0B |= (1 << TXEN0) | (1 << RXEN0);

    // make it 8-bit
    UCSR0C |= (1 << UCSZ01) | (1 << UCSZ00);

    // Set 1 stop bit
    UCSR0C &= ~(1 << USBS0);
}

/**
 * Check if there is any data transmitted, if there is then store it in the EEPROM
 */
void read_UART() {
    // return if there is nothing to read
    if (!USART_HAS_DATA) {
        return;
    }

    // character buffer for the data recieved
    char buffer[16];
    int i = 0;
    char c;

    // Read until it hits the newline
    while (i < sizeof(buffer) - 1) {
        // Read the byte and store it in the buffer
        c = receiveByte();
        // Check for carriage return
        if (c == '\r') {
            continue;
        }
        if (c == '\n') {
            // end for the new line
            break;
        }
        buffer[i++] = c;
    }
    // Add null temrinator to the end of the data string
    buffer[i] = '\0';

    // Get comma position
    char *comma = strchr(buffer, ',');
    // If there is no comma then return since the data did not come in right
    if (!comma) {
        return;
    }

    // Set comma as a null terminator to split the string
    *comma = '\0';

    // The first value is the threshold
    uint8_t new_threshold = atoi(buffer);
    // Second value is the pump time
    uint8_t new_pump_time = atoi(comma + 1);

    // Updated value
    int updated = 0;

    // Make sure the value is valid
    if (new_threshold >= 0 && new_threshold <= 100) {
        eeprom_update_byte(EE_THRESHOLD_ADDR, new_threshold);
        moisture_threshold = new_threshold;
        updated = 1;
    }

    if (new_pump_time >= 1 && new_pump_time <= 60) {
        eeprom_update_byte(EE_PUMPTIME_ADDR, new_pump_time);
        pump_time = new_pump_time;
        updated = 1;
    }

    // Send confirmation back to the program
    // Check if the eeprom was updated
    if (updated) {
        char out[20];
        itoa(moisture_threshold, out, 10);
        printString("OK,");
        printString(out);
        transmitByte(',');

        itoa(pump_time, out, 10);
        printString(out);
        transmitByte('\n');
        _delay_ms(50); // wait for UART to finish
    } else {
        // Print an error and send to the program
        printString("ERR\n");
    }
}

/**
 * Initialize interrupts
 */
void init_interrupts() {
    // Makes sure that the pull up ressistor is off
    PORTD &= ~(1 << PD2);

    // Enables interrupt for INT0
    EIMSK |= (1 << INT0);

    // Sets INT0 to 01 so the interrupt can trigger on any logical change
    EICRA |= (1 << ISC00);
    EICRA &= ~(1 << ISC01);

    // Activates interrupts
    sei();
}

/**
 * Writes a number to the LCD display
 */
void lcd_write_int(int num) {
    // Big enough for numbers used in this system
    char buffer[7];
    itoa(num, buffer, 10);
    lcd_write_string(buffer); // write the string
}

/**
 * Prints the water level as a percent to the LCD screen
 */
void lcd_print_water_level(int percentage) {
    // print the water level as a percentage
    lcd_set_cursor(0, 0);
    lcd_write_string("Level:      ");

    // print the Percentage of the water level
    lcd_set_cursor(0, 6);
    lcd_write_int((percentage));
    lcd_write_string("%");
}

/**
 * Prints the moisture as a percent to the LCD screen
 */
void lcd_print_moisture(int percent) {
    // Set on the second row
    lcd_set_cursor(1, 0);
    lcd_write_string("Moist:");
    lcd_set_cursor(1, 7);
    lcd_write_int(percent);
    lcd_write_string("%");
}

/**
 * Sets the RGB LED with the vlaues for red, green, and blue
 */
void set_RGB_LED(int red, int green, int blue) {
    // Red LED
    OCR0B = red;
    // Green LED
    OCR2A = green;
    // Blue LED
    OCR2B = blue;
}

/**
 * Sets the LED based ont he water level percentage
 */
void set_water_LED(int water_level_percentage) {

    // If water level percentage is greater than or equal to 66 (nearly full)
    if (water_level_percentage >= 66) {
        PORTD |= (1 << PD7); // green on
        PORTB &= ~((1 << PB1) | (1 << PB2)); // red & yellow off
    } else if (water_level_percentage >= 33) {
        // Mid range, yellow LED on
        PORTD &= ~(1 << PD7); // green off
        PORTB |= (1 << PB2); // yellow on
        PORTB &= ~(1 << PB1); // red off
    } else {
        // Lower range-empty
        PORTD &= ~(1 << PD7); // green off
        PORTB &= ~(1 << PB2); // yellow off
        PORTB |= (1 << PB1); // red on
    }
}

/**
 * SMA filtering for the moisture sensor
 */
unsigned int SMA_filtering(const int *sensor_buff, int buff_size) {
    // Sum of all items in buffer
    unsigned int sum = 0;

    // Iterate through the buffer and add it to the sum to get the average
    for (int i = 0; i < buff_size; i++) {
        sum += sensor_buff[i];
    }
    // Return the average of whats in the buffer as an integer
    return (sum / buff_size);
}

/**
 * Add values to a buffer, used for filtering
 */
void add_to_buffer(int *sensor_buff, int buff_size, int newVal) {
    // shift the list to the left (<<)
    for (int i = 0; i < buff_size - 1; i++) {
        sensor_buff[i] = sensor_buff[i + 1];
    }
    // Add new value to the end of the list
    sensor_buff[buff_size - 1] = newVal;
}

/**
 * Sets the RGB LED of the moisture percentage
 */
void set_moisture_LED(int percent) {
    // Set the color of the RGB LED based on the percent level of the moisture
    if (percent >= 80) {
        set_RGB_LED(255, 0, 255);
    } else if (percent >= 60) {
        set_RGB_LED(0, 0, 255);
    } else if (percent >= 40) {
        set_RGB_LED(0, 190, 0);
    } else if (percent >= 20) {
        set_RGB_LED(255, 255, 0);
    } else {
        set_RGB_LED(255, 0, 0);
    }
}

/**
 * Turns on the water pump to water the plant
 */
void water_plant() {
    // Set on LOW, turns motor on
    PORTB &= ~(1 << PB0);

    // Read the pump time from EEPROM
    int pump_t = pump_time * 100;
    
    // Delay to allow water to pump
    while (pump_t--) {
        _delay_ms(1);
    }

    // Turn off the pump
    PORTB |= (1 << PB0);
}

/**
 * Triggers the sonic sensor and gets a value back in CM
 * Displays to the LCD the water level percentage
 * Displays on the LEDs the water level
 */
void trigger_sonic() {
    // Reset the echo varibales
    echo_state = 0;
    echo_duration = 0;

    // Set PD4 low first so the first HIGH will be clean
    PORTD &= ~(1 << PD4);
    _delay_us(2); // wait 2 microseconds for smooth transition

    // Send the HIGH ping for 10 microseconds
    PORTD |= (1 << PD4);
    _delay_us(10);
    // Set PD4 to low to turn off the trig
    PORTD &= ~(1 << PD4);

    // Busy waiting loop for the echo state to start (waits for interrupt to start)
    while (echo_state == 0) { }

    // Busy wwaiting loop for echo_state to stop counting
    while (echo_state == 1) { }

    // Convert the duration to cm 
    int distance = echo_duration / 58;

    // Get the perentage of the distance
    int percent = 100 - ((distance * 100) / CONTAINER_SIZE);

    // invert the percent for the water level
    percent = 100 - percent;

    // Set water level on the LEDs
    set_water_LED(percent);

    // Set the water level percentage on the LCD
    lcd_print_water_level(percent);
}

/**
 * Convert ADC value into a percentage for the moisture.
 */
int moist_percentage(int adc_val) {
    // Set the range of the calibrated values
    int range = MOIST_DRY - MOIST_WET;
    // Get the scaled adc value (use uint_32_t to prevent overflow)
    uint32_t scaled = (MOIST_DRY - adc_val) * 100;
    // Get the percent of the moisture
    int percent = scaled / range;

    // Clamp it between 0-100%
    if (percent < 0) {
        percent = 0;
    } else if (percent > 100) {
        percent = 100;
    }

    return percent;
}

/** 
 * Reads Moisture sensor, and waters plant if moisture is below the threshold in the EEPROM
 * Returns the percentage
 */
int sample_mositure() {
    // start the conversion
    ADCSRA |= (1 << ADSC);

    // wait for conversion to finish
    while (ADCSRA & (1 << ADSC));
    
    // Combine the ADC value into an INT of size 16
    uint16_t adc_val = ADC;

    // Add to buffer for filtering
    add_to_buffer(moist_buffer, BUFF_SIZE, adc_val);
    // get the filtered value
    unsigned int filtered_val = SMA_filtering(moist_buffer, BUFF_SIZE);

    int percentage = moist_percentage(filtered_val);

    // Put the percentage on the LED
    set_moisture_LED(percentage);
    // Put the percentage on the LCD
    lcd_print_moisture(percentage);

    return percentage;
}

/**
 * Main function
 */
int main(void) {
    // Init function calls
    init_pins();
    init_timer1();
    init_interrupts();
    init_ADC();
    init_PWM();
    init_UART();
    lcd_init();
    init_eeprom();

    // time elapsed in seconds
    int time_elapsed = 0;
    int moist_percentage = 0;

    // Initial sensor readings
    trigger_sonic();
    sample_mositure();

    // Main loop to run sensors and display them
    while (1) {
        // 1 ms time passing
        _delay_ms(1);
        time_elapsed++;

        read_UART();

        // If 30 seconds pass, check if the motor needs to be pumped
        if (time_elapsed == 30000) {
            // If percentage is lower than the threshold then water the plant
            if (moist_percentage < moisture_threshold) {
                water_plant();
            }

            // reset the time elapsed
            time_elapsed = 0;
        }

        // Every 3 seconds trigger the sonic sensor and smaple the moisture
        if (time_elapsed % 3000 == 0) {
            trigger_sonic();
            // Update the moist percentage every 3 seconds (18 seconds to fill the buffer)
            moist_percentage = sample_mositure();
        }
    }

    return 0;
}

/**
 * Activates interrupt on state change
 */
ISR(INT0_vect) {
    // Check if it is a rising edge (on HIGH)
    if (PIND & (1 << PD2)) {
        TCNT1 = 0; // reset the timer
        echo_state = 1; // set the state to counting
    } 
    else { 
        // If it is not a rising edge, then that means it is a falling edge (on LOW)
        echo_duration = TCNT1;
        echo_state = 0;
    }
}

