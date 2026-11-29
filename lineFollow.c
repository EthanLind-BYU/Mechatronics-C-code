#include <xc.h>
#include "functions.h"
#include "interrupts.h"
#include "lineFollow.h"
#include "qrd.h"

static unsigned int LEFT_FAST = 2900 + 400;// Max speed PWM
static unsigned int LEFT_MEDIUM = 3500;
static unsigned int LEFT_SLOW = 39000 + 400;

static unsigned int RIGHT_FAST = 3200 + 400;// Max speed PWM
static unsigned int RIGHT_MEDIUM = 3500;
static unsigned int RIGHT_SLOW = 42000 + 400;

enum {STRAIGHT, SLOW_RIGHT, FAST_RIGHT, SLOW_LEFT, FAST_LEFT, STOP};
static int PATH = STRAIGHT;




// void line_follow_check() {
// //    if (QRDM < THRESHOLD) { // checks if middle is on the line
// //        PATH = STRAIGHT;
// //    }
// //    else if (QRDR < THRESHOLD) // checks if the right QRD is on the line
// //      {
// //        PATH = FAST_RIGHT;
// //    }
// //    else if (QRDL < THRESHOLD) // checks if the left QRD is on the line.
// //    {
// //        PATH = FAST_LEFT;
// //    }
// //    else if (QRDL < THRESHOLD && QRDR <= THRESHOLD && QRDM <= THRESHOLD) { // checks if all of them are on the line
// //        PATH = STRAIGHT;
// //    }
// // note that if all of them get off of the line, it will be stuck in the state that it was in earlier to keep turning until it hits the line again
    

//     switch (PATH) {
//         case STRAIGHT:
//             L_MOTOR = LEFT_FAST;
//             L_DC = L_MOTOR/2;
//             R_MOTOR = RIGHT_FAST;
//             R_DC = R_MOTOR/2;
//             if (QRDL > THRESHOLD) {PATH = SLOW_RIGHT;} // less than means it is on the white line
//             if (QRDR > THRESHOLD) {PATH = SLOW_LEFT;}
//           break;
//         case SLOW_RIGHT:
//             R_MOTOR = RIGHT_SLOW;
//             R_DC = R_MOTOR/2;
// //            R_DC = 0;
//             L_MOTOR = LEFT_MEDIUM;
//             L_DC = L_MOTOR/2;
//     //        if (QRDM > THRESHOLD) {PATH = FAST_RIGHT;}
//             if (QRDL < THRESHOLD) {PATH = STRAIGHT;}
//           break;
//     //    case FAST_RIGHT:
//     //        R_MOTOR = SLOW;
//     //        R_DC = R_MOTOR/2;
//     //        L_MOTOR = FAST;
//     //        L_DC = L_MOTOR/2;
//     //        if (QRDM < THRESHOLD) {PATH = STRAIGHT;}
//     //      break;
//         case SLOW_LEFT:
//             R_MOTOR = RIGHT_MEDIUM;
//             R_DC = R_MOTOR/2;
//             L_MOTOR = LEFT_SLOW;
//             L_DC = L_MOTOR/2;
// //            L_DC = 0;
//     //        if (QRDM > THRESHOLD) {PATH = FAST_LEFT;}
//             if (QRDR < THRESHOLD) {PATH = STRAIGHT;}
//           break;
//     //    case FAST_LEFT:
//     //        R_MOTOR = FAST;
//     //        R_DC = R_MOTOR/2;
//     //        L_MOTOR = SLOW;
//     //        L_DC = L_MOTOR/2;
//     //        if (QRDM < THRESHOLD) {PATH = SLOW_LEFT;}
//     //      break;
//         case STOP:
//             R_DC = 0;
//             L_DC = 0;
//             break;
//       }

// }



















// Define sensor weights for 3-sensor array
const int SENSOR_WEIGHTS[3] = {-1, 0, +1};

//determine a normalized location value for the robot (this is a good place where things could get mixed up)
int calculate_error(int sensor_values[3]) {
    int weighted_sum = 0;
    int total_signal = 0;
   
    for (int i = 0; i < 3; i++) {
        // Invert sensor values: line = dark = high reflection difference
        // Assuming digital read after ADC: 0 = light, 1023 = dark
        int inverted = 1023 - sensor_values[i];
        //weighted_sum shows which side of the robot has the higher signal. negative is to the left, positive is to the right
        weighted_sum += inverted * SENSOR_WEIGHTS[i];
        //total_signal shows the total signal strength, ignoring which side it is one.
        total_signal += inverted;
   }
   
    // Avoid division by zero (no line detected)
    if (total_signal == 0) {
        return 0; // No line - maintain last known error
   }
    //dividing these two gives a normalized estimate as to where the robot is.
    return weighted_sum / total_signal;
}

typedef struct {
    float Kp;  // Proportional gain
    float Ki;  // Integral gain
    float Kd;  // Derivative gain
    float setpoint;
    float previous_error;
    float integral;
} PID_Controller;

// We need to decide what these values are going to be for the PID calculate function (trial and error)
void pid_init(PID_Controller *pid, float Kp, float Ki, float Kd) {
    pid->Kp = Kp;
    pid->Ki = Ki;
    pid->Kd = Kd;
    pid->setpoint = 0;
    pid->previous_error = 0;
    pid->integral = 0;
}

float pid_calculate(PID_Controller *pid, float current_position) {
    // Calculate error (position relative to setpoint)
    float error = pid->setpoint - current_position;
   
    // Proportional term
    float P = pid->Kp * error;
   
//    // Integral term (with anti-windup limit)
//    pid->integral += error;
//    // Clamp integral to prevent windup
//    if (pid->integral > 100) pid->integral = 100;
//    if (pid->integral < -100) pid->integral = -100;
//    float I = pid->Ki * pid->integral;
   
//    // Derivative term
//    float derivative = error - pid->previous_error;
//    float D = pid->Kd * derivative;
   
    // Store current error for next iteration
    pid->previous_error = error;
   
    // Total PID output
    //return P + I + D;
    return P;
}

void calculate_wheel_speeds(int pid_output, volatile uint16_t *left_speed, volatile uint16_t *right_speed) {
    //change these numbers to change lowest and highest speeds
    int base_speed = 50000;  // Nominal forward speed (0-255 PWM)
    int max_speed = 5000;
    int min_speed = 65000;   // is this the correct value for the minimum speed?
  
    // **** confirm if what follows is correct ****
    // PID output positive = robot left of line = need to turn right 
    // So increase right wheel speed, decrease left wheel speed
    // If changes are not big/fast enough, maybe we can try multiplying the PID output (either here or in the PID function)
    *left_speed = base_speed + pid_output;
    *right_speed = base_speed - pid_output;
   
    // Clamp to valid PWM range
    if (*left_speed < max_speed) *left_speed = max_speed;
    if (*left_speed > min_speed) *left_speed = min_speed;
    if (*right_speed < max_speed) *right_speed = max_speed;
    if (*right_speed > min_speed) *right_speed = min_speed;
}

void line_follow_check(void) {   
    // Initialize PID controller
    PID_Controller pid;
    // Change these initial values maybe
    pid_init(&pid, 5, 0.0, 0.25);  // Start with no integral
//    
    int sensor_values[3];
    sensor_values[0] = QRDL;
    sensor_values[1] = QRDM;
    sensor_values[2] = QRDR;
    
    // Calculate position error
    int position_error = calculate_error(sensor_values);
    
    // Get PID correction
    int correction = pid_calculate(&pid, position_error);
    
    // Calculate wheel speeds
    calculate_wheel_speeds(correction, &L_MOTOR, &R_MOTOR);
        
    // Apply to motors
    L_DC = L_MOTOR/2;
    R_DC = R_MOTOR/2;
    
//    delay_ms(10);  // 100Hz control loop; We probably shouldn't have this.
}
