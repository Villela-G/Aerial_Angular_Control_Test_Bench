/**
 * @file    ctrl_pid.h
 * @author  Guilherme Villela (villela.guilherme@usp.br)
 * @brief   Arm angle PID in two forms (positional, incremental) behind controller.h; the PID_* constants.
 * @version 0.1
 * @date    2026-09-29
 *
 * @copyright Copyright (c) 2026
 */

#ifndef CTRL_PID_H
#define CTRL_PID_H

#include "controller.h"

/* Arm angle controller (APP_PID_CONTROL). Actions in per mil (ADR-0002).
 * Two forms of the same PID share the error, the D term (on the measurement,
 * first-order filter, clamped) and the output bound +-PID_U_MAX; the form is
 * chosen from the menu at run time (0 positional, 1 incremental) through the
 * controller_t interface (controller.h): ctrlPidPositional and
 * ctrlPidIncremental below. Run-time selection deviates from the compile-time
 * rule of ADR-0003 (ADR-0005, for the side-by-side comparison in the course).
 *  - Positional: u = Kp e + i + d, with i += Ki Ts e_i, e_i zeroed when it
 *    would push into the side where u saturated last tick (one-sided freeze),
 *    and i clamped to +-PID_LIM_INT. Ki = 0 gives a PD.
 *  - Incremental (velocity form), the difference equation of the discrete
 *    controller: du = Kp (e[k] - e[k-1]) + Ki Ts e[k] + (d[k] - d[k-1]),
 *    u[k] = sat(u[k-1] + du). It accumulates on its own saturated output, so
 *    the actuator bound also bounds the integration: no integrator state, no
 *    anti-windup. Ki must stay > 0 here: with Ki = 0 the increment has no
 *    memory of the absolute error and u drifts to an undefined offset. */
#define PID_SETPOINT_DEG  0.0f   /* target angle from the zeroed reference */
#define PID_REF_LIM_DEG   45.0f  /* reference saturation: |setpoint| never above this */
#define PID_KP            3.0f   /* action per degree of error */
#define PID_KI            2.5f   /* action per degree-second of error; > 0 in the incremental form */
#define PID_TS_S          0.01f  /* controller period, the TIM2 tick */
#define PID_LIM_INT       150.0f /* positional form: integrator state clamp, action units */
#define PID_KD            0.1f  /* action per degree/s of arm rate; 0.0f = PI only */
#define PID_D_FC_HZ       50.0f  /* corner of the first-order filter on the derivative */
/* Filter coefficient alpha = Ts / (Ts + tau), tau = 1 / (2 pi fc): 0.386 at
 * 10 Hz, 0.758 at 50 Hz (Nyquist, the filter is nearly off). A single
 * encoder count flip (0.075 deg in one tick, 7.5 deg/s, see ENC_DEG_PER_COUNT)
 * hits the output with Kd * alpha * 7.5 action units. Bench values of 2026-09-21: Kp 2.5,
 * Ki 2.5, Kd 0.02, fc 50 Hz (tested as Ki 0.5, Kd 0.1 with PID_TS_S 0.05,
 * the same controller once Ts is written as the real 0.01 s tick). Found
 * with the positional form; the incremental form has the same steady-state
 * equation, so they are the starting point, to be confirmed on the bench. */
#define PID_D_ALPHA       (PID_TS_S / (PID_TS_S + 1.0f / (6.2831853f * PID_D_FC_HZ)))
#define PID_LIM_D         300.0f /* D term clamp, action units: safety net for a count glitch */
#define PID_BASE_ACTION   200    /* both motors sit here at zero error */
#define PID_IDLE_ACTION   200    /* floor: motors keep spinning while the controller runs */
#define PID_MAX_ACTION    700    /* safety clamp per motor */
/* Output bounds: |u| up to here the differential right-left equals u; the
 * per-motor clamp [PID_IDLE_ACTION, PID_MAX_ACTION] is only the safety net. */
#define PID_U_MAX         ((float)(PID_MAX_ACTION - PID_BASE_ACTION))
#if PID_BASE_ACTION < PID_IDLE_ACTION
#error "PID_BASE_ACTION below PID_IDLE_ACTION: both motors sit on the floor for |u| < IDLE - BASE (dead zone)"
#endif
#define PID_DIRECTION     -1     /* -1 if the arm moves away from the setpoint (runbook) */
#define PID_TELEMETRY_DIV 1U     /* one telemetry line per tick: samples 10 ms apart in the log */

/* The three forms, selected from the menu (ADR-0005). Both share the D term,
 * the output bound and the telemetry line; only the accumulation differs. */
extern controller_t ctrlPidPositional;
extern controller_t ctrlPidIncremental;
extern controller_t ctrlPidAula;        /* course structure: Tustin I, backward D on the error */

/**
  * @brief  Reference saturation: the setpoint never leaves +-PID_REF_LIM_DEG.
  */
float pidSaturateRef(float ref_deg);

#endif /* CTRL_PID_H */
