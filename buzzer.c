#include <avr/eeprom.h>
#include <avr/io.h>
#include <util/delay.h>
#include <stdio.h>
#include <avr/interrupt.h>
 

#include "buzzer.h"

uint16_t frequency[4] = { 500, 300, 500, 300 };
uint16_t max_count[4] = { 62, 104, 62, 104};; //calculated from 16000000 / (2 * frequency * 256)

volatile uint16_t cnt = 0;
volatile uint8_t curr_tone = 0;
volatile uint8_t is_playing = 0;


void buzzer_init(void)
{
    DDRC |= (1 << PC3);

    TCCR0A |= (1 << WGM01); //CTC mode, WGM01 = 1, WGM00 = 0
    TIMSK0 |= (1 << OCIE0A); //enable interrupt 

}

void buzzer_start(void)
{
    //only start playing if not already playing
    if(is_playing == 0){
        play_note();
        is_playing = 1;
    }
}

void play_note(void)
{
    TCCR0B &= ~((1 << CS02) | (1 << CS01) | (1 << CS00)); //stop timer
    TCNT0 = 0; // reset timer
    OCR0A = max_count[curr_tone]; //set the target count
    cnt = frequency[curr_tone]/2; //freq * 2 * 0.25
    TCCR0B |= (1 << CS02); //set prescaler = 256 and start timer
}

ISR(TIMER0_COMPA_vect)
{
    PORTC ^= (1 << PC3); 
    if (cnt > 0) {
        cnt--;
    }

    else{
        curr_tone++;
        if (curr_tone > 3) {
            curr_tone = 0;
            is_playing = 0;
            PORTC &= ~(1 << PC3); 
            TCCR0B &= ~((1 << CS02) | (1 << CS01) | (1 << CS00)); // clear bits to stop timer
        }
        else{
            play_note();
        }
    }
}