//TEST


#include <xc.h>
#include "qrd.h"
#include "functions.h"
#include "lineFollow.h"
#include "interrupts.h"
#include "canyon.h"
// Configuration bits for thePIC24F16KA301.
#pragma config FNOSC = FRC      // 8 MHz internal oscillator
#pragma config POSCMOD = NONE   // No external crystal, frees RA2/RA3 for I/O
#pragma config OSCIOFNC = OFF   // RA3 is normal I/O instead of clock output
#pragma config SOSCSRC = DIG    // RA4/RB4 usable as digital I/O
#pragma config FWDTEN = OFF     // Watchdog off, otherwise the chip resets itself periodically

//Create a list of all possible states the car can be in
enum {
    LOOKING_FOR_LINE,
    LINE_FOLLOWING,
    CANYON,
    LASER_POINTING,
    IDLE
} state;

int main(void)
{

    // Post scaling by 1
    _RCDIV = 0b000;
    
    // CLEAR REGISTERS
    LATA = 0;
    LATB = 0;
    TRISA = 0;
    TRISB = 0;
    ANSA = 0;
    ANSB = 0;
    _TRISA2 = 1;  //set-up input for pin 7, AN13 (Laser photodiode)
    _TRISB14 = 1; //set-up input for pin 17, AN10, ping-pong ball photodiode

    // Initiallize motor pins: 
    // pwm (OC2 pin 4, OC3 pin 5)
    // interrupts used for the stepper motors.
    motors_init();

    // Initiallize canyon pins:
    // Digital input on RB7 (pin 11), RB8 (pin 12), RB9 (pin 13)
    canyon_init();
    
    // Setup of the QRDs
    qrd_init();


    // CONFIGURE TIMERS
    // Timer 1
    _TON = 1; // Timer ON
    _TCS = 0; // Timer Clock Source = internal clock
    _TCKPS = 0b10; // Pre scale the timer by a factor of 64

    // Stepper PWM (OC2, OC3) and the OC2 step-counting interrupt are configured in motors_init()

    // Turn on PWM for pin14 (OC1 = servo, not set up yet)
    // OC1CON1 = 0x1C06;
    // OC1CON2 = 0x001F;

    // Initialize the state
   state = LOOKING_FOR_LINE;
//    state = LASER_POINTING;
//     state = LINE_FOLLOWING;
//    servo_angle(0);
//    LASER = 0;
    accelerate(1,1,7500);//sets to forward and the a speed of 7500
    static int ball_dropped = 0;
    static int ball_recieved = 0;
    static int canyon_navigated = 0;
    int qrdb = 0;
    int laser_sensor = 0;
//    int laser_found = 0;
//    for (unsigned long i = 0; i < 300000; i++); What is this for??
    int needed_angle = 0;
    int line_found = 0; // variable for finding the line when leaving the lander
    int i = 0;
    
    while (1) {
        switch (state){

            case LOOKING_FOR_LINE:
                // L_MOTOR = 7500;
                // R_MOTOR = 7500;
                // L_DC = L_MOTOR/2;
                // R_DC = R_MOTOR/2;
               if (line_found == 0){
                move(1,1,20);
                line_found = 1;
                }
               line_follow_check();
//                if (QRDL > THRESHOLD && QRDR > THRESHOLD && QRDM > THRESHOLD)
               if (!LAND_SENSOR)
                {
                    move(1,1,165); // align the line from the qrd sensors to wheel "axle"
                    turn_left();
//                   turn_left_slow(); // just testing this 
                    drive_forward(1); // set both wheels forward again
                    state = LINE_FOLLOWING;
                }
                break;

            
            case LINE_FOLLOWING:
               line_follow_check();
               if (QRDB < 1500){qrdb = 1;}               
               if (QRDL >= THRESHOLD && QRDM >= THRESHOLD && QRDR >= THRESHOLD && !CANYON_DETECTOR) // checks for the end of the line 
                  {
                    state = CANYON;
                    canyon_navigated = 1;
                  }
        
               if (SAMPLE_SCAN > 2300 && !ball_recieved) // Ball Pick Up
                   {
                   pick_up_ball();
                   ball_recieved = 1;
                   }
                if (!RIGHT_WALL && !LEFT_WALL && !ball_dropped &&ball_recieved){ // Ball Drop Off
                    ball_drop(qrdb);
                    ball_dropped = 1;
                }
                if (!LAND_SENSOR && ball_dropped && canyon_navigated && QRDM < THRESHOLD)//an idea we could add if necessary, have it report when each task is complete, so that if it misreads it knows if the ball has been dropped and the canyon has happened.
                {
                    move(1,1,7*17.56);
                    // for (unsigned long i = 0; i < 30000; i++);
                    // for (unsigned long i = 0; i < 30000; i++);
                    // for (unsigned long i = 0; i < 30000; i++);

                    turn_right_laser();
                    accelerate(0,0,7500);
                    drive_backward(75);
                    state = LASER_POINTING;
                    laser_sensor = LASER_DETECT;
                    
                }
               break;

            case CANYON:
                if (QRDL <= THRESHOLD && QRDM <= THRESHOLD && QRDR <= THRESHOLD && LEFT_WALL == 0) {// checks for the start of the line 
                    move(1,1,12*17.56); // align the line from the qrd sensors to wheel "axle"
                    turn_right();
                    accelerate(1,1,5000); // set both wheels forward again
                    state = LINE_FOLLOWING;
                }
                else if (QRDL <= THRESHOLD && QRDM <= THRESHOLD && QRDR <= THRESHOLD && RIGHT_WALL == 0) {// checks for the start of the line 
                    move(1,1,12*17.56); // align the line from the qrd sensors to wheel "axle"
                    turn_left();
                    accelerate(1,1,5000); // set both wheels forward again
                    state = LINE_FOLLOWING;
                }
                else {
                    canyon_check();
                }
                break;

            case LASER_POINTING:
                R_DC = 0;
                L_DC = 0;
                _TRISB4 = 0;   // Pin 9,  Left DIR
                _TRISA4 = 0;   // Pin 10, Right DIR
                _TRISB0 = 0;   // Pin 4,  OC2 PWM  Left STEP
                _TRISB1 = 0;   // Pin 5,  OC3 PWM  Right STEP  
                OC2CON1bits.OCM = 0;
                OC3CON1bits.OCM = 0;
                while(i < 2500){
                    ANGLE = ANGLE - 1;
                    if (LASER_DETECT > laser_sensor){
                        laser_sensor = LASER_DETECT;
                        needed_angle = ANGLE;
                    }
                    i = i+1;
                    for (unsigned long i = 0; i < 150; i++);
                }
//                servo_angle(needed_angle);
                servo_angle(needed_angle);
                for (unsigned long i = 0; i < 60000; i++);
                LASER = 1;
                state = IDLE;

//                
//                if (LASER_DETECT > laser_sensor){
//                    laser_sensor = LASER_DETECT;
//                    laser_found = 1;
//                    LASER = 0;
//                } 
//                if (laser_found && (laser_sensor-1500) > LASER_DETECT){
//                    state = IDLE;
//                    LASER = 1;
//                }

                break;

            case IDLE:
                if (0){

                }
                else if (0){

                }
                else {

                }
                break;

        
    }

    }
}
