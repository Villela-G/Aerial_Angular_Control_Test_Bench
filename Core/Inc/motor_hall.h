/**
 * @file    motor_hall.h
 * @author  Guilherme Villela (villela.guilherme@usp.br)
 * @brief   Cumulative counts of the two motor Hall encoders (TIM3, TIM4 in quadrature).
 * @version 0.1
 * @date    2026-10-26
 *
 * @copyright Copyright (c) 2026
 */

#ifndef MOTOR_HALL_H
#define MOTOR_HALL_H

#include "main.h"
#include <stdint.h>

/* Counts per motor revolution: A2212 12N14P, 7 pole pairs x 4 edges of the
 * two quadrature Hall sensors. Used by the host to turn counts into RPM;
 * measured on the bench by the runbook motor-acquisition-sequence.md. */
#define MOTOR_HALL_CPR 28

typedef enum
{
  MOTOR_RIGHT = 0,   /* TIM1_CH1N (PA7) drives it */
  MOTOR_LEFT = 1,    /* TIM1_CH2N (PB0) drives it */
} motor_side_t;

void motorHallReset(void);
void motorHallUpdate(void);
int32_t motorHallCounts(motor_side_t side);

#endif /* MOTOR_HALL_H */
