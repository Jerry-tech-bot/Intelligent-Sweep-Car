#include "pid.h"

void PID_Init(PID *pid, float p, float i, float d, float max_out, float max_int) {
    pid->kp = p;
    pid->ki = i;
    pid->kd = d;
    pid->error = 0;
    pid->last_error = 0;
    pid->prev_error = 0;
    pid->error_int = 0;
    pid->target = 0;
    pid->actual = 0;
    pid->output = 0;
    pid->max_output = max_out;
    pid->max_integral = max_int;
}

void PID_Clear(PID *pid){
	pid->kp = 0;
	pid->ki = 0;
	pid->kd = 0;
	pid->error = 0;
	pid->last_error = 0;
	pid->prev_error = 0;
	pid->error_int = 0;
	pid->target = 0;
	pid->actual = 0;
	pid->output = 0;
	pid->max_output = 0;
	pid->max_integral = 0;
}

void PID_ResetState(PID *pid) {
    pid->error = 0;
    pid->last_error = 0;
    pid->prev_error = 0;
    pid->error_int = 0;
    pid->target = 0;
    pid->actual = 0;
    pid->output = 0;
}

float PID_Positional_Update(PID *pid, float target, float actual) {
    pid->target = target;
    pid->actual = actual;
    
    pid->error = target - actual;
    
    pid->error_int += pid->error;
    // 积分限幅
    if (pid->error_int > pid->max_integral) {
        pid->error_int = pid->max_integral;
    } else if (pid->error_int < -pid->max_integral) {
        pid->error_int = -pid->max_integral;
    }
    
    float diff = pid->error - pid->last_error;
    
    // 位置式PID公式
    pid->output = pid->kp * pid->error + pid->ki * pid->error_int + pid->kd * diff;
    
    // 输出限幅
    if (pid->output > pid->max_output) {
        pid->output = pid->max_output;
    } else if (pid->output < -pid->max_output) {
        pid->output = -pid->max_output;
    }
    
    pid->last_error = pid->error;
    
    return pid->output;
}

float PID_Incremental_Update(PID *pid, float target, float actual) {
    pid->target = target;
    pid->actual = actual;
    
    pid->error = target - actual;
    
    // 增量式PID公式:
    // dOut = Kp * [e(k) - e(k-1)] + Ki * e(k) + Kd * [e(k) - 2e(k-1) + e(k-2)]
    float p_term = pid->kp * (pid->error - pid->last_error);
    float i_term = pid->ki * pid->error;
    float d_term = pid->kd * (pid->error - 2.0f * pid->last_error + pid->prev_error);
    
    float increment = p_term + i_term + d_term;
    
    pid->output += increment;
    
    // 输出限幅
    if (pid->output > pid->max_output) {
        pid->output = pid->max_output;
    } else if (pid->output < -pid->max_output) {
        pid->output = -pid->max_output;
    }
    
    // 更新历史误差
    pid->prev_error = pid->last_error;
    pid->last_error = pid->error;
    
    return pid->output;
}