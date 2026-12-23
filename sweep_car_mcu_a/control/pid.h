#ifndef __PID_H
#define __PID_H

typedef struct{
	float kp, ki, kd;
	float error, last_error, prev_error, error_int;
	float target, actual, output;
	float max_change, max_output;
	float max_integral;
}PID;

void PID_Init(PID *pid, float p, float i, float d, float max_out, float max_int);
void PID_Clear(PID *pid);
void PID_ResetState(PID *pid);
float PID_Positional_Update(PID *pid, float target, float actual);
float PID_Incremental_Update(PID *pid, float target, float actual);

#endif
