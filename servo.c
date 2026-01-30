#include <avr/io.h>
#include <util/delay.h>
#include <stdio.h>
#include <avr/interrupt.h>
 
#include "servo.h"



void servo_init(void) //timer 2 initialization
{
    DDRB |= (1 << PB3);
    uint8_t INITIAL_PWM = 35;
    //the following code is from the lab manual
    TCCR2A |= (0b11 << WGM20);  // Fast PWM mode, modulus = 256
    TCCR2A |= (0b10 << COM2A0); // Turn D11 on at 0x00 and off at OCR2A
    OCR2A = INITIAL_PWM;        // Initial pulse width (calculate this)
    TCCR2B |= (0b111 << CS20);  // Prescaler = 1024 for 16ms period
}

void servo_turn(uint8_t speed_whole)
{
    if (speed_whole > 100) {
        speed_whole = 100;
    }
    OCR2A = (35 - ((23 * speed_whole) / 100));
}