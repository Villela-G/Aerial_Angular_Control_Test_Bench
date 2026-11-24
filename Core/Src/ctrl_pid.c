/**
 * @file    ctrl_pid.c
 * @author  Guilherme Villela (villela.guilherme@usp.br)
 * @brief   Arm angle PID, positional and incremental forms, behind controller.h (ADR-0008). No HAL here: compiles on a PC.
 * @version 0.1
 * @date    2026-09-29
 *
 * @copyright Copyright (c) 2026
 */

#include "ctrl_pid.h"

/* Both forms share one state: only one of them runs at a time, and the D
 * term (angle of the previous tick, filter) is the same for both. */
/* PID controller state. Shared: the angle of the previous tick and the
 * filtered derivative. Positional form: the integrator and the output
 * saturation flags of the previous tick (high, low). Incremental form: the
 * previous saturated output u[k-1] (the only accumulator), the previous error
 * e[k-1] and previous D term d[k-1] for the differences. Classroom form: it
 * shares u[k-1] and e[k-1] and adds e[k-2] for the second difference of the
 * derivative. The three terms of the last step go to controller_t.tel_*: the
 * P, I and D terms in the positional form, the three components of du in the
 * incremental and classroom ones. */
static float pidInteg = 0.0f;
static uint8_t pidSatHigh = 0U;
static uint8_t pidSatLow = 0U;
static float pidUPrev = 0.0f;
static float pidErrPrev = 0.0f;
static float pidErrPrev2 = 0.0f;
static float pidDPrev = 0.0f;
static float pidPrevAngleDeg = 0.0f;
static float pidDFilt = 0.0f;

/**
  * @brief  Engagement reset: the state of both forms (integrator and flags;
  *         u[k-1], e[k-1], d[k-1]) and the derivative filter are zeroed, and
  *         the current angle is taken as the previous sample so the first
  *         tick does not differentiate against a stale angle. With
  *         u[k-1] = 0 and e[k-1] = 0 the first increment of the incremental
  *         form is (Kp + Ki Ts) e[0], the same start as the positional one.
  *         Called once when the controller starts, so a run never inherits
  *         the state of a previous one.
  * @param  angle_deg arm angle at engagement.
  */
static void pidReset(controller_t *self, float angle_deg)
{
  pidInteg = 0.0f;
  pidSatHigh = 0U;
  pidSatLow = 0U;
  pidUPrev = 0.0f;
  pidErrPrev = 0.0f;
  pidErrPrev2 = 0.0f;
  pidDPrev = 0.0f;
  pidPrevAngleDeg = angle_deg;
  pidDFilt = 0.0f;
  self->tel_p = 0.0f;
  self->tel_i = 0.0f;
  self->tel_d = 0.0f;
}

/**
  * @brief  Reference saturation: the setpoint never leaves +-PID_REF_LIM_DEG.
  */
float pidSaturateRef(float ref_deg)
{
  if (ref_deg > PID_REF_LIM_DEG)
  {
    return PID_REF_LIM_DEG;
  }
  if (ref_deg < -PID_REF_LIM_DEG)
  {
    return -PID_REF_LIM_DEG;
  }
  return ref_deg;
}

/**
  * @brief  Derivative term on the measurement. The raw rate is the angle
  *         difference over one tick, in the loop sign frame (-DIRECTION, so a
  *         positive d still means "raise the angle"); the setpoint never
  *         enters, so a reference step gives no kick. A first-order filter
  *         (PID_D_ALPHA) smooths the encoder quantization before the gain,
  *         and the term is clamped to +-PID_LIM_D as a safety net.
  * @param  angle_deg arm angle of this tick.
  * @retval D term, action units.
  */
static float derivativeTerm(float angle_deg)
{
  float d_raw = -(float)PID_DIRECTION * (angle_deg - pidPrevAngleDeg) / PID_TS_S;
  float d_term;

  pidPrevAngleDeg = angle_deg;
  pidDFilt += PID_D_ALPHA * (d_raw - pidDFilt);
  d_term = PID_KD * pidDFilt;
  if (d_term > PID_LIM_D)
  {
    d_term = PID_LIM_D;
  }
  else if (d_term < -PID_LIM_D)
  {
    d_term = -PID_LIM_D;
  }
  return d_term;
}

/**
  * @brief  One positional PID step. P acts on the raw error; the integrator
  *         receives a copy of the error that is zeroed when it would push
  *         further into the side where the output saturated last tick
  *         (one-sided freeze, anti-windup), and its state is clamped to
  *         +-PID_LIM_INT. D enters the sum before the output bound, so the
  *         saturation flags describe the real actuator state.
  * @param  error_deg error in the loop sign frame (positive u raises the angle).
  * @param  angle_deg arm angle of this tick, for the derivative.
  * @retval u, action units, bounded to +-PID_U_MAX.
  */
static float pidStepPositional(controller_t *self, float error_deg, float angle_deg)
{
  float d_term = derivativeTerm(angle_deg);
  float err_i = error_deg;
  float u;

  if ((pidSatHigh && (error_deg > 0.0f)) || (pidSatLow && (error_deg < 0.0f)))
  {
    err_i = 0.0f;
  }
  pidInteg += PID_KI * err_i * PID_TS_S;
  if (pidInteg > PID_LIM_INT)
  {
    pidInteg = PID_LIM_INT;
  }
  else if (pidInteg < -PID_LIM_INT)
  {
    pidInteg = -PID_LIM_INT;
  }

  self->tel_p = PID_KP * error_deg;
  self->tel_i = pidInteg;
  self->tel_d = d_term;
  u = self->tel_p + self->tel_i + self->tel_d;
  pidSatHigh = (u > PID_U_MAX) ? 1U : 0U;
  pidSatLow = (u < -PID_U_MAX) ? 1U : 0U;
  if (pidSatHigh)
  {
    u = PID_U_MAX;
  }
  else if (pidSatLow)
  {
    u = -PID_U_MAX;
  }
  return u;
}

/**
  * @brief  One incremental PID step (velocity form):
  *           du   = Kp (e[k] - e[k-1]) + Ki Ts e[k] + (d[k] - d[k-1])
  *           u[k] = sat(u[k-1] + du)
  *         P and D enter as differences, I as the integral increment; the
  *         sum is accumulated on the output itself. The stored u[k-1] is the
  *         SATURATED value, so while the output sits at +-PID_U_MAX the
  *         accumulation stops there and nothing builds up beyond the actuator
  *         range: this is what replaces the anti-windup of the positional
  *         form. Storing the unsaturated value would bring the windup back.
  * @param  error_deg error in the loop sign frame (positive u raises the angle).
  * @param  angle_deg arm angle of this tick, for the derivative.
  * @retval u, action units, bounded to +-PID_U_MAX.
  */
static float pidStepIncremental(controller_t *self, float error_deg, float angle_deg)
{
  float d_term = derivativeTerm(angle_deg);
  float u;

  self->tel_p = PID_KP * (error_deg - pidErrPrev);
  self->tel_i = PID_KI * PID_TS_S * error_deg;
  self->tel_d = d_term - pidDPrev;
  u = pidUPrev + self->tel_p + self->tel_i + self->tel_d;

  if (u > PID_U_MAX)
  {
    u = PID_U_MAX;
  }
  else if (u < -PID_U_MAX)
  {
    u = -PID_U_MAX;
  }
  pidUPrev = u;  /* saturated: bounds the accumulation */
  pidErrPrev = error_deg;
  pidDPrev = d_term;
  return u;
}

/**
  * @brief  One step of the PID as taught in the control course (Aula 6):
  *         C = P (1 + I/Ti + Td D) with the integral by Tustin and the
  *         derivative by backward rectangular, ON THE ERROR and unfiltered:
  *           du   = Kp (e[k] - e[k-1])
  *                + Ki Ts/2 (e[k] + e[k-1])
  *                + Kd/Ts (e[k] - 2 e[k-1] + e[k-2])
  *           u[k] = sat(u[k-1] + du)
  *         with Kp = P, Ki = P/Ti, Kd = P Td. The same difference equation
  *         as C(z) = [z^2(2TsP + PTs^2/Ti + 2PTd) + z(PTs^2/Ti - 2TsP - 4PTd)
  *         + 2PTd] / [2Ts(z^2 - z)]. Compared to pidStepIncremental(): the
  *         integral averages two errors (half a step less delay) and the
  *         derivative acts on the error, so a setpoint step kicks the output
  *         and encoder quantization reaches it unfiltered. The stored u[k-1]
  *         is the saturated value, as in the other forms.
  * @param  error_deg error in the loop sign frame (positive u raises the angle).
  * @param  angle_deg arm angle of this tick (unused here: D is on the error).
  * @retval u, action units, bounded to +-PID_U_MAX.
  */
static float pidStepClassroom(controller_t *self, float error_deg, float angle_deg)
{
  float u;

  (void)angle_deg;
  self->tel_p = PID_KP * (error_deg - pidErrPrev);
  self->tel_i = PID_KI * PID_TS_S * 0.5f * (error_deg + pidErrPrev);
  self->tel_d = (PID_KD / PID_TS_S) * (error_deg - 2.0f * pidErrPrev + pidErrPrev2);
  u = pidUPrev + self->tel_p + self->tel_i + self->tel_d;

  if (u > PID_U_MAX)
  {
    u = PID_U_MAX;
  }
  else if (u < -PID_U_MAX)
  {
    u = -PID_U_MAX;
  }
  pidUPrev = u;  /* saturated: bounds the accumulation */
  pidErrPrev2 = pidErrPrev;
  pidErrPrev = error_deg;
  return u;
}

controller_t ctrlPidPositional =
{
  .name = "PID posicao",
  .tag = 'P',
  .tel_scale = 1.0f,       /* terms in action units */
  .reset = pidReset,
  .step = pidStepPositional,
};

controller_t ctrlPidIncremental =
{
  .name = "PID velocidade",
  .tag = 'V',
  .tel_scale = 100.0f,     /* components of du in hundredths of action */
  .reset = pidReset,
  .step = pidStepIncremental,
};

controller_t ctrlPidAula =
{
  .name = "PID aula",
  .tag = 'A',
  .tel_scale = 100.0f,     /* components of du in hundredths of action */
  .reset = pidReset,
  .step = pidStepClassroom,
};
