/**
 * @file    controller.h
 * @author  Guilherme Villela (villela.guilherme@usp.br)
 * @brief   Common interface of the arm angle controllers (HAL-free, ADR-0008).
 * @version 0.1
 * @date    2026-09-29
 *
 * @copyright Copyright (c) 2026
 */

#ifndef CONTROLLER_H
#define CONTROLLER_H

#include <stdint.h>

/* A controller is a struct with two functions and its telemetry terms. The
 * tick in main.c only calls reset() at engagement and step() every 10 ms and
 * prints tag, tel_* and u: it never looks inside the controller, so a new
 * controller is one file that fills a controller_t and one line in the menu.
 * Files that implement a controller include no HAL header: they compile on a
 * PC against a simulated arm as they do on the board. */
typedef struct controller controller_t;

struct controller
{
  const char *name;   /* printed when the menu selects it */
  char tag;           /* first field of the telemetry line, e.g. 'P', 'V' */
  float tel_scale;    /* factor applied to tel_* before they print as int */
  /* Engagement: clear the state, take the current angle as the previous
   * sample so the first step does not differentiate against a stale value. */
  void (*reset)(controller_t *self, float angle_deg);
  /* One step: error in the loop sign frame (positive u raises the angle),
   * the angle of this tick for the derivative; returns u in action units,
   * already bounded to the actuator range. */
  float (*step)(controller_t *self, float error_deg, float angle_deg);
  float tel_p;        /* the three terms of the last step, for telemetry */
  float tel_i;
  float tel_d;
};

#endif /* CONTROLLER_H */
