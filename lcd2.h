#ifndef LCD2_H_
#define LCD2_H_

#include <avr/io.h>
#include <util/delay.h>

// LCD pins
#define LCD_RS PB4
#define LCD_EN PB5

#define LCD_D4 PC2
#define LCD_D5 PC3
#define LCD_D6 PC4
#define LCD_D7 PC5

// Commands
#define LCD_CLEAR        0x01
#define LCD_HOME         0x02
#define LCD_ENTRYMODE    0x06
#define LCD_DISPLAY_ON   0x0C
#define LCD_FUNCTION_SET 0x28

void lcd_init(void);
void lcd_command(uint8_t cmd);
void lcd_write_char(char c);
void lcd_write_string(const char *str);
void lcd_set_cursor(uint8_t row, uint8_t col);

#endif
