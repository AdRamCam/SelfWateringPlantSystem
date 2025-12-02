#include "lcd2.h"

/* Send one 4-bit nibble to PC2–PC5 */
static void lcd_send_nibble(uint8_t nibble)
{
    // Clear D4–D7 pins
    PORTC &= ~((1 << LCD_D4) | (1 << LCD_D5) | (1 << LCD_D6) | (1 << LCD_D7));

    // Set the 4 bits
    if (nibble & 0x01) PORTC |= (1 << LCD_D4);
    if (nibble & 0x02) PORTC |= (1 << LCD_D5);
    if (nibble & 0x04) PORTC |= (1 << LCD_D6);
    if (nibble & 0x08) PORTC |= (1 << LCD_D7);

    // Pulse enable
    PORTB |= (1 << LCD_EN);
    _delay_us(1);
    PORTB &= ~(1 << LCD_EN);
    _delay_us(50);
}

/* Send full byte in 4-bit mode */
static void lcd_send_byte(uint8_t byte, uint8_t is_data)
{
    if (is_data)
        PORTB |= (1 << LCD_RS);
    else
        PORTB &= ~(1 << LCD_RS);

    // Upper nibble first
    lcd_send_nibble(byte >> 4);
    // Lower nibble
    lcd_send_nibble(byte & 0x0F);
}

/* Public command and data functions */
void lcd_command(uint8_t cmd)
{
    lcd_send_byte(cmd, 0);
}

void lcd_write_char(char c)
{
    lcd_send_byte(c, 1);
}

void lcd_write_string(const char *str)
{
    while (*str)
        lcd_write_char(*str++);
}

/* Set cursor (0-based indexing) */
void lcd_set_cursor(uint8_t row, uint8_t col)
{
    uint8_t address = (row == 0 ? 0x00 : 0x40) + col;
    lcd_command(0x80 | address);
}

/* LCD initialization */
void lcd_init(void)
{
    // Set DDR for all pins
    DDRB |= (1 << LCD_RS) | (1 << LCD_EN);
    DDRC |= (1 << LCD_D4) | (1 << LCD_D5) | (1 << LCD_D6) | (1 << LCD_D7);

    _delay_ms(50);  // LCD power-up delay

    // Initialization sequence for 4-bit mode
    lcd_send_nibble(0x03);
    _delay_ms(5);
    lcd_send_nibble(0x03);
    _delay_us(200);
    lcd_send_nibble(0x03);
    _delay_us(200);
    lcd_send_nibble(0x02); // Enter 4-bit mode

    // Function set: 4-bit mode, 2 line, 5x8 font
    lcd_command(LCD_FUNCTION_SET);
    // Display off
    lcd_command(0x08);
    // Clear display
    lcd_command(LCD_CLEAR);
    _delay_ms(2);
    // Entry mode set: increment cursor, no shift
    lcd_command(LCD_ENTRYMODE);
    // Display ON, cursor off
    lcd_command(LCD_DISPLAY_ON);
}
