/**
 * @file    motor_hall.c
 * @author  Guilherme Villela (villela.guilherme@usp.br)
 * @brief   Cumulative counts of the two motor Hall encoders (TIM3, TIM4 in quadrature).
 *
 * Each motor carries two DRV5011 latches in quadrature, read by a 16-bit timer
 * in encoder mode. The counter wraps at 65536, so every tick the difference
 * from the previous read is taken as int16_t and added to a 32-bit
 * accumulator: the wrap is harmless while one tick moves fewer than 32768
 * counts (at 28 counts per turn, millions of RPM). No RPM here: the host
 * chooses the window (ADR-0009).
 * @version 0.1
 * @date    2026-10-26
 *
 * @copyright Copyright (c) 2026
 */

#include "motor_hall.h"

extern TIM_HandleTypeDef htim3;   /* main.c, CubeMX generated */
extern TIM_HandleTypeDef htim4;

/* Which timer reads which motor. Inherited from the TCC firmware (TIM4 right,
 * TIM3 left) and checked by hand on the bench before the first run (runbook
 * motor-acquisition-sequence.md): if the sides come out swapped, swap these
 * two lines. */
#define HALL_RIGHT_TIM htim4
#define HALL_LEFT_TIM  htim3

/* Per motor: last raw counter value and the cumulative signed count. */
static uint16_t hallPrev[2];
static int32_t hallAcc[2];

/**
  * @brief  Raw 16-bit counter of one motor's timer.
  */
static uint16_t hallRead(motor_side_t side)
{
  return (uint16_t)__HAL_TIM_GET_COUNTER((side == MOTOR_RIGHT) ? &HALL_RIGHT_TIM : &HALL_LEFT_TIM);
}

/**
  * @brief  Start a run: both counters sampled as the reference, counts zeroed.
  */
void motorHallReset(void)
{
  for (int side = MOTOR_RIGHT; side <= MOTOR_LEFT; side++)
  {
    hallPrev[side] = hallRead((motor_side_t)side);
    hallAcc[side] = 0;
  }
}

/**
  * @brief  Accumulate the counts of both motors since the last call. Called
  *         once per 10 ms tick.
  */
void motorHallUpdate(void)
{
  for (int side = MOTOR_RIGHT; side <= MOTOR_LEFT; side++)
  {
    uint16_t cnt = hallRead((motor_side_t)side);

    hallAcc[side] += (int16_t)(uint16_t)(cnt - hallPrev[side]);
    hallPrev[side] = cnt;
  }
}

/**
  * @brief  Cumulative signed count of one motor since motorHallReset().
  * @param  side MOTOR_RIGHT or MOTOR_LEFT.
  * @retval counts; the sign follows the counting direction of that board.
  */
int32_t motorHallCounts(motor_side_t side)
{
  return hallAcc[side];
}
