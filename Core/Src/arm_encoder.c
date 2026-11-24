/**
 * @file    arm_encoder.c
 * @author  Guilherme Villela (villela.guilherme@usp.br)
 * @brief   Arm angle from the TIM5 quadrature counter, nominal scale, zero and stops measured before each run (ADR-0011).
 * @version 0.2
 * @date    2026-09-29
 *
 * @copyright Copyright (c) 2026
 */

#include "arm_encoder.h"
#include "bench_uart.h"
#include <stdio.h>

extern TIM_HandleTypeDef htim5;   /* main.c, CubeMX generated */

/* Arm encoder line, set by encoderCalibrate(). Zero scale until the two
 * calibration points are taken: the controller never runs before that. */
static float encDegPerCount = 0.0f;
static float encZeroCounts = 0.0f;

/**
  * @brief  Arm angle in degrees for a TIM5 quadrature count: nominal scale,
  *         zero and sign set by encoderCalibrate() (positive towards the
  *         +ENC_STOP_DEG stop).
  */
float countsToDeg(int32_t counts)
{
  return ((float)counts - encZeroCounts) * encDegPerCount;
}

/**
  * @brief  Arm angle from the TIM5 quadrature counter, in degrees.
  */
float armAngleDeg(void)
{
  return countsToDeg((int32_t)__HAL_TIM_GET_COUNTER(&htim5));
}

/**
  * @brief  Signed degrees per count (+-ENC_DEG_PER_COUNT, the sign from the
  *         calibration), for the run header; 0 before the calibration.
  */
float encoderDegPerCount(void)
{
  return encDegPerCount;
}

/**
  * @brief  Stop angle measured by the calibration: half the span between the
  *         two stops on the nominal scale.
  * @param  c_neg  Count at the -ENC_STOP_DEG stop.
  * @param  c_pos  Count at the +ENC_STOP_DEG stop.
  * @return Angle of each stop from the zero, in degrees (>= 0).
  */
static float stopDegFromCounts(int32_t c_neg, int32_t c_pos)
{
  int32_t span = c_pos - c_neg;

  if (span < 0)
  {
    span = -span;
  }
  return 0.5f * (float)span * ENC_DEG_PER_COUNT;
}

/**
  * @brief  Arm encoder calibration at the two stops, before the loop
  *         (blocking prompts). The arm is held at the -ENC_STOP_DEG stop, B1,
  *         then at the +ENC_STOP_DEG stop, B1. The scale is the nominal
  *         ENC_DEG_PER_COUNT; the two counts give the zero (their midpoint),
  *         the sign (positive angle is the +ENC_STOP_DEG side whatever the
  *         counting direction of the encoder) and the measured stop angle.
  *         A stop further than ENC_STOP_TOL_DEG from ENC_STOP_DEG (arm not at
  *         the stops, encoder losing counts or dead) is refused and the two
  *         points are asked again. One line "C,c_neg,c_pos,dpc,stop" is
  *         printed (dpc = signed deg per count x 10000, stop = measured stop
  *         angle x 100) so a log can be converted and the stops followed run
  *         to run.
  */
void encoderCalibrate(void)
{
  int32_t c_neg;
  int32_t c_pos;
  float stop_deg;
  char line[48];

  for (;;)
  {
    uartPrintLine("Braco em -45. Botao.");
    wait_user();
    c_neg = (int32_t)__HAL_TIM_GET_COUNTER(&htim5);
    uartPrintLine("Braco em +45. Botao.");
    wait_user();
    c_pos = (int32_t)__HAL_TIM_GET_COUNTER(&htim5);
    stop_deg = stopDegFromCounts(c_neg, c_pos);
    if ((stop_deg >= ENC_STOP_DEG - ENC_STOP_TOL_DEG) &&
        (stop_deg <= ENC_STOP_DEG + ENC_STOP_TOL_DEG))
    {
      break;
    }
    {
      long stop_x10 = (long)(stop_deg * 10.0f + 0.5f);

      sprintf(line, "Enc mediu +-%ld.%ld graus. De novo.\r\n", stop_x10 / 10, stop_x10 % 10);
      uartPrint(line);
    }
  }

  encDegPerCount = (c_pos > c_neg) ? ENC_DEG_PER_COUNT : -ENC_DEG_PER_COUNT;
  encZeroCounts = 0.5f * ((float)c_pos + (float)c_neg);
  sprintf(line, "C,%ld,%ld,%ld,%ld\r\n", (long)c_neg, (long)c_pos,
          (long)(encDegPerCount * 10000.0f), (long)(stop_deg * 100.0f + 0.5f));
  uartPrint(line);
}
