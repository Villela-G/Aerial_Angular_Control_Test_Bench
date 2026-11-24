/**
 * @file    arm_encoder.h
 * @author  Guilherme Villela (villela.guilherme@usp.br)
 * @brief   Arm angle from the TIM5 quadrature counter: fixed scale, zero and stops from the calibration.
 * @version 0.2
 * @date    2026-09-29
 *
 * @copyright Copyright (c) 2026
 */

#ifndef ARM_ENCODER_H
#define ARM_ENCODER_H

#include "main.h"
#include <stdint.h>

/* Arm encoder scale (ADR-0011): 1600 counts per turn of the encoder shaft
 * (400 lines x4 quadrature), which turns ENC_PULLEY_RATIO times per arm turn,
 * so 4800 counts per arm turn and 0.075 deg per count. The scale is fixed;
 * the calibration (APP_PID_CONTROL) holds the arm at the -ENC_STOP_DEG and
 * +ENC_STOP_DEG stops, one B1 each, and the two counts give the zero (their
 * midpoint), the sign and the measured stop angle. Measured 2026-10-26: stops
 * at +-45.3 to +-45.5 deg (1208 to 1213 counts apart). */
#define ENC_COUNTS_PER_ENC_REV 1600   /* LPD3806, 400 lines x4 */
#define ENC_PULLEY_RATIO       3      /* encoder shaft turns per arm turn */
#define ENC_COUNTS_PER_ARM_REV (ENC_COUNTS_PER_ENC_REV * ENC_PULLEY_RATIO)
#define ENC_DEG_PER_COUNT      (360.0f / (float)ENC_COUNTS_PER_ARM_REV)
#define ENC_STOP_DEG           45.0f  /* nominal stop angle, each side of the zero */
#define ENC_STOP_TOL_DEG       2.0f   /* measured stop further than this from nominal: refused */

float countsToDeg(int32_t counts);
float armAngleDeg(void);
float encoderDegPerCount(void);   /* signed scale, 0 before the calibration */
void encoderCalibrate(void);

#endif /* ARM_ENCODER_H */
