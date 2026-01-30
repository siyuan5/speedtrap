/********************************************
 *
 *  Name: Steven Tang
 *  Email: siyuanta@usc.edu
 *  Section: Wed 3:30pm
 *  Assignment: Project
 *
 ********************************************/

#include <avr/eeprom.h>
#include <avr/io.h>
#include <util/delay.h>
#include <stdio.h>
#include <avr/interrupt.h>
 
#include "lcd.h"
#include "buzzer.h"
#include "servo.h"

volatile uint8_t timer_timeout = 0;   
volatile uint8_t start_triggered = 0; 
volatile uint8_t stop_triggered = 0;
volatile uint8_t speed_high_or_low = 0;
volatile uint8_t new_state = 0, old_state = 0;
volatile uint8_t changed = 1; 
volatile uint8_t a = 0, b = 0;
volatile uint8_t limit_low = 1;
volatile uint8_t limit_high = 99;
uint8_t violation_cnt = 0;

void timer1_init(void);
void timer1_start(void);
void timer1_stop(void);

 
int main(void)
{
    // PD2, PD3 = inputs for sensors 
    DDRD &= ~((1 << PD2) | (1 << PD3));


    // PB4 is high speed limit
    // PB5 is low speed limit
    DDRB &= ~((1 << PB4) | (1 << PB5));
    PORTB |= (1 << PB4) | (1 << PB5);

    //PC4 is red led, PC5 is blue led
    DDRC |= (1 << PC4) | (1 << PC5);
    PORTC |= (1 << PC4) | (1 << PC5); //turn them off initially

    // PC1 and PC2 for rotary encoder
    DDRC &= ~((1 << PC1) | (1 << PC2));
    PORTC |= (1 << PC1) | (1 << PC2);


    // PD1 = output for timing LED
    DDRD |= (1 << PD1);
    

        
    lcd_init();
    timer1_init();
    buzzer_init();
    servo_init();
    sei();  

    //load the speed limits from eeprom
    limit_low = eeprom_read_byte((void *) 100);
    limit_high = eeprom_read_byte((void *) 200);
    if (limit_low == 0xFF || limit_low > 99 || limit_low < 1){
        limit_low = 1;
    }
    if (limit_high == 0xFF || limit_high > 99 || limit_high < 1){
        limit_high = 99;
    }
 
    //splash screen
    lcd_writecommand(1);
    lcd_moveto(0,2);
    lcd_stringout("Steven Tang");
    lcd_moveto(1,2);
    char birthday[7];
    snprintf(birthday, 7, "%s %d", "Dec", 14);
    lcd_stringout(birthday);
    _delay_ms(1000);
    lcd_writecommand(1);

    // enable pin change interrupts for start and stop sensors
    PCICR |= (1 << PCIE2); 
    PCMSK2 |= (1 << PCINT18) | (1 << PCINT19);
    //also pin change interrupt for high and low speed limits
    PCICR |= (1 << PCIE0);
    PCMSK0 |= (1 << PCINT4) | (1 << PCINT5);
    //also pin change interrupt for rotary encoder
    PCICR |= (1 << PCIE1);
    PCMSK1 |= (1 << PCINT9) | (1 << PCINT10);

    while (1) {
        changed = 1;
        lcd_writecommand(1);
        lcd_moveto(0, 0);
        lcd_stringout("Clear sensors");
        
        while ( (!(PIND & (1 << PD2))) || (!(PIND & (1 << PD3))) ) {
            if(changed == 1) {
                lcd_moveto(1, 0);
                char speed_limit_buf[20];
                if (speed_high_or_low == 0) { 
                    snprintf(speed_limit_buf, 20, ">Low:%2d  High:%2d", limit_low, limit_high);
                } else { 
                    snprintf(speed_limit_buf, 20, " Low:%2d >High:%2d", limit_low, limit_high);
                }
                lcd_stringout(speed_limit_buf);
                eeprom_update_byte((void *) 100, limit_low);
                eeprom_update_byte((void *) 200, limit_high);
            }
            changed = 0;
            _delay_ms(10);
        }

        lcd_moveto(0, 0);
        lcd_stringout("Waiting Sensor1");
 
        // Wait for start sensor interrupt to trigger
        start_triggered = 0;
        while (!start_triggered) {
            if(changed == 1) {
                lcd_moveto(1, 0);
                char speed_limit_buf[20];
                if (speed_high_or_low == 0) { 
                    snprintf(speed_limit_buf, 20, ">Low:%2d  High:%2d", limit_low, limit_high);
                } else { 
                    snprintf(speed_limit_buf, 20, " Low:%2d >High:%2d", limit_low, limit_high);
                }
                lcd_stringout(speed_limit_buf);
                eeprom_update_byte((void *) 100, limit_low);
                eeprom_update_byte((void *) 200, limit_high);
            }
            changed = 0;
            _delay_ms(10);
        }

        lcd_writecommand(1);
        lcd_moveto(0, 0);
        lcd_stringout("Waiting Sensor2");
        
        uint8_t timeout = 0;

        // Wait for stop sensor interrupt or timeout
        stop_triggered = 0;
        timer_timeout = 0;
        while (!stop_triggered && !timer_timeout) {
            _delay_ms(10);
        }

        if (timer_timeout) { //it's been 4s
            timeout = 1;            
        }


        lcd_writecommand(1);

        if (timeout) {
            lcd_moveto(0, 0);
            lcd_stringout("TIMEOUT ERROR");
        } 
        else {
            uint32_t count = TCNT1;
            lcd_moveto(0, 0);
            lcd_stringout("Timer count:");
            lcd_moveto(0, 0);
            uint32_t microseconds = (uint32_t)count * 64;
            uint32_t speed_whole = 0;
            uint32_t speed_decimal = 0;
            uint32_t temp = 3810000UL; //3.81 cm, 1000000 us = 1s, 3.81/microseconds = 3.81*1000000 = 3810000
            speed_whole = temp/microseconds;
            uint32_t rem = temp % microseconds;
            speed_decimal = (rem * 1000UL) / microseconds; 
            char buf[20];
            snprintf(buf, 20, "%lu.%03lu cm/s", speed_whole, speed_decimal);
            lcd_stringout(buf);

            //servo logic 
            servo_turn(speed_whole);
            _delay_ms(50);
            //buzzer logic
            if (speed_whole < limit_low ){
                violation_cnt++;
                PORTC |= (1 << PC4);   //red off
                PORTC &= ~(1 << PC5);  //blue on
            }
            else if (speed_whole > limit_high){
                violation_cnt++;
                PORTC &= ~(1 << PC4);  //red on
                PORTC |= (1 << PC5);   //blue off
            }
            else{
                violation_cnt = 0;
                PORTC |= (1 << PC4);  //red off
                PORTC |= (1 << PC5);   //blue off
            }
            if (violation_cnt >= 3){
                buzzer_start();
                violation_cnt = 0;
            }
        }
        _delay_ms(2000);
    }
 
    return 0;  
}
 



void timer1_init(void)
{
    TCCR1A = 0;

    // CTC mode (clear on compare match with OCR1A)
    TCCR1B = (1 << WGM12);     // WGM12=1, WGM13=0

    TCNT1 = 0;

    TIMSK1 |= (1 << OCIE1A); //enable interrupt 
    
    //set ceiling
    //16,000,000 / 1024 = 15625 HZ 
    //15625 * 4 = 62500 but we start from 0 so 4s is 62499 tick/s
    OCR1A = 62499;            

}


void timer1_start(void)
{
    timer_timeout = 0;             
    TCNT1 = 0; 

    // set prescaler = 1024
    TCCR1B |= (1 << CS12) | (1 << CS10);
}
 
void timer1_stop(void)
{
    // clear prescaler bits to stop timer
    TCCR1B &= ~((1 << CS12) | (1 << CS11) | (1 << CS10));
}
 


ISR(PCINT2_vect)
{

    if (!(PIND & (1 << PD2))) {
        // PD2 is blocked so start timer
        if (start_triggered == 0) { 
            timer1_start();
            PORTD |= (1 << PD1); // turn on timing LED
            start_triggered = 1;
        }
    }
    if (!(PIND & (1 << PD3))) {
        // PD3 is blocked so stop timer
        timer1_stop();
        PORTD &= ~(1 << PD1);   // turn off timing LED
        stop_triggered = 1;
    }
}

ISR(PCINT0_vect)
{
    if (!(PINB & (1 << PB4))) {
        // PB4 is pressed so set high speed limit
        speed_high_or_low = 1;
        changed = 1;

    }
    if (!(PINB & (1 << PB5))) {
        // PB5 is pressed so set low speed limit
        speed_high_or_low = 0;
        changed = 1;
    }
}

ISR(PCINT1_vect)
{
	uint8_t x = PINC;
	a = x & (1 << PC2);
	b = x & (1 << PC1);
	if (a != 0){
		a = 1;
	}
	else{
		a = 0;
	}
	if (b != 0){
		b = 1;
	}
	else{
		b = 0;
	}
	if (old_state == 0) {
		if (a == 1){
			new_state = 1;
		}
		if (b == 1){
			new_state = 3;
		}
	}
	else if (old_state == 1) {
		if (a == 0){
			new_state = 0;
		}
		if (b == 1){
			new_state = 2;
		}
	}
	else if (old_state == 2) {
		if (a == 0){
			new_state = 3;
		}
		if (b == 0){
			new_state = 1;
		}
	}
	else {   // old_state = 3
		if(a == 1){
			new_state = 2;
		}
		if(b == 0){
			new_state = 0;
		}
	}

	// If state changed, update the value of old_state,
	// and set a flag that the state has changed.
	if (new_state != old_state) {
		
		// Update speed limit based on direction
		if (((new_state-old_state) == -1) || ((new_state-old_state) == 3)){ //clockwise
			if (speed_high_or_low == 0) {
				if(limit_low < limit_high){
                    limit_low++;
                }
			}
			else {
				if(limit_high < 99){
                    limit_high++;
                }
			}
		}
		else if (((new_state-old_state) == 1) || ((new_state-old_state) == -3)){ //counterclockwise
			if (speed_high_or_low == 0) {
				if(limit_low > 1){
                    limit_low--;
                }
			}
			else {
				if(limit_high > limit_low){
                    limit_high--;
                }
			}
		}
		
		old_state = new_state;
		changed = 1;
	}
}


ISR(TIMER1_COMPA_vect)
{
    timer1_stop();                         
    timer_timeout = 1;                   
    PORTD &= ~(1 << PD1);       // turn off timing LED
}

