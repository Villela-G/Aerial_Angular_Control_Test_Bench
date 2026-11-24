/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "bench_uart.h"
#include "arm_encoder.h"
#include "ctrl_pid.h"
#include "motor_hall.h"

/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#define MAX_CONTROL_ACTION 950 /* 95.0 %: 1.95 ms pulse */
#define MIN_CONTROL_ACTION 50  /* 5.0 %: 1.05 ms pulse */
/* Application mode, chosen at compile time (this firmware has no menu).
 * Override from the build with -DAPP_MODE=<n>. */
#define APP_ACQUISITION 0   /* action sequence on the chosen motor, ADC and both Hall counts streamed (AA) */
#define APP_ENCODER_GT  1   /* right motor at action 150, arm encoder counts streamed */
#define APP_PID_CONTROL 2   /* arm angle PID controller */
#ifndef APP_MODE
#define APP_MODE APP_ACQUISITION
#endif
/* TEMP(menu): serial menu from the archived firmware, kept only to ease the
 * bench tests of 2026-09-15 (ESC calibration without reflashing). It also
 * selects the PID form (ADR-0005), so it ships in V1. DELETE this define and
 * every block guarded by it before V2; set to 0 to build without it. */
#define MENU_TEMP 1
/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/
ADC_HandleTypeDef hadc1;

I2C_HandleTypeDef hi2c1;

TIM_HandleTypeDef htim1;
TIM_HandleTypeDef htim2;
TIM_HandleTypeDef htim3;
TIM_HandleTypeDef htim4;
TIM_HandleTypeDef htim5;

UART_HandleTypeDef huart2;
DMA_HandleTypeDef hdma_usart2_tx;

/* USER CODE BEGIN PV */
volatile uint8_t flag_control =0;
volatile uint8_t flag_button = 0;
volatile uint8_t flag_adc = 0;
volatile uint32_t g_adc_raw = 0;
char pData[64];
#if APP_MODE == APP_PID_CONTROL
/* The controller run by pidControlTick(), chosen from the menu (ADR-0005);
 * any controller_t works here, the tick never looks inside it (ADR-0008). */
static controller_t *ctrl = &ctrlPidIncremental;
#endif
#if APP_MODE == APP_ACQUISITION
/* Motor driven by the acquisition sequence, chosen from the menu; the other
 * one stays at action 0. */
static motor_side_t acq_motor = MOTOR_RIGHT;
#endif


/**
  * @brief  Command both motors with a control action in per mil (0..1000).
  *         TIM1_CH1N (PA7) -> right motor
  *         TIM1_CH2N (PB0) -> left motor
  *
  *         The complementary (N) outputs drive the ESC signal pins directly
  *         (no optocoupler), polarity HIGH, 1 us per step. The action is
  *         offset by 1000 us, so the pulse is 1000 + action us: 0 -> 1 ms
  *         (ESC minimum), 1000 -> 2 ms (ESC maximum). This keeps the ESC
  *         protocol out of the control code, which only sees 0..1000.
  *
  * @param  u_dir_perc_x10: right motor action, per mil (0..1000)
  * @param  u_esq_perc_x10: left motor action, per mil (0..1000)
  * @note   The clamp below only protects the compare register (0..ARR+1);
  *         actions above 1000 land past the 2 ms end of the ESC window.
  */
void Motor_SetDutyCycle(int16_t u_dir_perc_x10, int16_t u_esq_perc_x10)
{
  uint16_t period = __HAL_TIM_GET_AUTORELOAD(&htim1); /* = TIM1.Period = 9999 */

  /* Saturate so the compare register never overflows (0 .. period+1) */
  if (u_dir_perc_x10 < 0)               u_dir_perc_x10 = 0;
  if (u_dir_perc_x10 > (int16_t)period+1) u_dir_perc_x10 = (int16_t)period+1;

  if (u_esq_perc_x10 < 0)               u_esq_perc_x10 = 0;
  if (u_esq_perc_x10 > (int16_t)period+1) u_esq_perc_x10 = (int16_t)period+1;
  /* +1000 us: the ESC protocol (1..2 ms pulse) stays out of the action */
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_1, (uint32_t)(u_dir_perc_x10+1000)); /* motor 1 - CH1N / PA7 */
  __HAL_TIM_SET_COMPARE(&htim1, TIM_CHANNEL_2, (uint32_t)(u_esq_perc_x10+1000)); /* motor 2 - CH2N / PB0 */
}
/**
  * @brief  TIM2 update-interrupt ("elapsed time") callback. It paces the main
  *         loop: only sets the flag, all processing stays in the while(1).
  */
void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim)
{
  if (htim->Instance == TIM2)
  {
    flag_control = 1;
  }
}

/**
  * @brief  Common HAL external-interrupt (EXTI) callback, called for any pin
  *         configured in IT mode. Only B1 (PC13) is handled here: it just
  *         sets a flag consumed by wait_user() / abortRequested().
  */
void HAL_GPIO_EXTI_Callback(uint16_t GPIO_Pin)
{
  if (GPIO_Pin == GPIO_PIN_13)
  {
    flag_button = 1;
  }
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef* hadc)
{
	g_adc_raw = HAL_ADC_GetValue(hadc);
	flag_adc = 1;
}
/**
  * @brief  Toggle LD2 `repetitions` times, 20 ms apart (boot signal).
  */
void blink_led(int repetitions, int delay)
{
	for(int i=0; i< repetitions; i++)
	{
	  HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
	  HAL_Delay(delay);
	}
}

/**
  * @brief  Block until the B1 button is pressed, then clear the flag.
  */
void wait_user()
{
	while(!flag_button)
	{
		HAL_Delay(10);
	}
	flag_button = 0;
}


#if MENU_TEMP
/* ---- TEMP(menu): DELETE before V2 (see MENU_TEMP) ------------------------ */
typedef enum
{
#if APP_MODE == APP_PID_CONTROL
  PID_POSICAO = 0,       /* run the positional PID */
  PID_VELOCIDADE = 1,    /* run the incremental (velocity form) PID */
  PID_AULA = 2,          /* run the PID with the course structure (Tustin I, backward D on the error) */
  CALIBRA_ESC = 3,       /* choose motor(s), 2 ms pulse, wait, 1 ms pulse; back to the menu */
#elif APP_MODE == APP_ACQUISITION
  MOTOR_DIREITO = 0,     /* run the sequence on the right motor */
  MOTOR_ESQUERDO = 1,    /* run the sequence on the left motor */
  CALIBRA_ESC = 2,       /* choose motor(s), 2 ms pulse, wait, 1 ms pulse; back to the menu */
#else
  HEARTBEAT_LED = 0,     /* nothing to run: continue to the compiled APP_MODE */
  CALIBRA_ESC = 1,       /* choose motor(s), 2 ms pulse, wait, 1 ms pulse; back to the menu */
#endif
} FINITE_STATE_MACHINE;

/**
  * @brief  Menu option 1: ESC calibration. Outputs stopped, action 1000 (2 ms)
  *         on the chosen motor(s) before the boards are powered, then action 0
  *         (1 ms) on both so the ESC stores both ends. Ends with the outputs
  *         disabled; the caller re-enables them at action 0.
  */
static void runEscCalibration(void)
{
  uartPrintLine("ESC:");

  uint8_t motor = uartPromptChar("Motor d/e/a: ", "dea");
  int16_t right_full = (motor != 'e') ? 1000 : 0;
  int16_t left_full = (motor != 'd') ? 1000 : 0;

  HAL_TIMEx_PWMN_Stop(&htim1, TIM_CHANNEL_1);
  HAL_TIMEx_PWMN_Stop(&htim1, TIM_CHANNEL_2);
  uartPrintLine("1. Sem helices, motores DESLIGADOS. Botao -> 2 ms");
  wait_user();
  Motor_SetDutyCycle(right_full, left_full);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
  HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2);
  uartPrintLine("2. Ligue, bips, botao -> 1 ms");
  wait_user();
  Motor_SetDutyCycle(0, 0);
  uartPrintLine("3. Bips, botao");
  wait_user();
  Motor_SetDutyCycle(0, 0);
  HAL_TIMEx_PWMN_Stop(&htim1, TIM_CHANNEL_1);
  HAL_TIMEx_PWMN_Stop(&htim1, TIM_CHANNEL_2);
  uartPrintLine("ESC ok. Desligue os ESCs.");
}

static FINITE_STATE_MACHINE showMenu(void)
{
  uartPrintLine("");
  uartPrintLine("Bancada (menu temporario)");
#if APP_MODE == APP_PID_CONTROL
  uartPrintLine("0 PID posicao");
  uartPrintLine("1 PID velocidade");
  uartPrintLine("2 PID aula");
  uartPrintLine("3 ESC");

  uint8_t choice = uartPromptChar("Opcao: ", "0123");
#elif APP_MODE == APP_ACQUISITION
  uartPrintLine("0 Motor direito");
  uartPrintLine("1 Motor esquerdo");
  uartPrintLine("2 ESC");

  uint8_t choice = uartPromptChar("Opcao: ", "012");
#else
  uartPrintLine("0 Continuar");
  uartPrintLine("1 ESC");

  uint8_t choice = uartPromptChar("Opcao: ", "01");
#endif

  return (FINITE_STATE_MACHINE)(choice - '0');
}

/**
  * @brief  Run the temporary menu until a run is chosen. ESC calibration
  *         returns to the menu; in the PID build options 0/1/2 pick the
  *         controller (ctrl), in the acquisition build 0/1 pick the motor
  *         (acq_motor), in the encoder build 0 just continues.
  */
static void menuRun(void)
{
  for (;;)
  {
    FINITE_STATE_MACHINE choice = showMenu();

    if (choice == CALIBRA_ESC)
    {
      runEscCalibration();
      continue;
    }
#if APP_MODE == APP_PID_CONTROL
    switch (choice)
    {
      case PID_VELOCIDADE:
        ctrl = &ctrlPidIncremental;
        break;
      case PID_AULA:
        ctrl = &ctrlPidAula;
        break;
      default:
        ctrl = &ctrlPidPositional;
        break;
    }
    uartPrintLine(ctrl->name);
#elif APP_MODE == APP_ACQUISITION
    acq_motor = (choice == MOTOR_ESQUERDO) ? MOTOR_LEFT : MOTOR_RIGHT;
    uartPrintLine((acq_motor == MOTOR_LEFT) ? "Motor esquerdo" : "Motor direito");
#endif
    return;
  }
}
/* ---- end TEMP(menu) ------------------------------------------------------ */
#endif

#if APP_MODE == APP_ACQUISITION
#define ACQ_N_STEPS      21    /* actions in the sequence */
#define ACQ_SAMPLE_TICKS 200   /* 2 s on each action */
#define ACQ_PAUSE_TICKS  10    /* 100 ms more on the same action before the next one */
#define ACQ_STEP_TICKS   (ACQ_SAMPLE_TICKS + ACQ_PAUSE_TICKS)

/**
  * @brief  One 10 ms tick of the acquisition sequence on acq_motor: step
  *         tick / ACQ_STEP_TICKS applies acqAction[step] (per mil) for 2 s plus
  *         the 100 ms pause, the other motor stays at 0. Every tick, pauses
  *         included, streams one line "AA,tick,step,action,adc,hall_r,hall_l"
  *         (ADR-0009): raw ADC of the load cell and the cumulative Hall counts
  *         of both motors, so one run gives thrust and RPM of the driven motor
  *         and the windmilling of the idle one. 21 x 210 = 4410 lines.
  * @param  tick 10 ms tick counter since the run started.
  * @retval 1 while the sequence runs, 0 once it is over.
  */
static uint8_t acquisitionTick(uint32_t tick)
{
  static const int16_t acqAction[ACQ_N_STEPS] = {0, 600, 900, 600, 200, 200, 500, 900, 900, 400, 0,
                                                 400, 500, 200, 500, 600, 900, 900, 500, 400, 0};
  uint32_t step = tick / ACQ_STEP_TICKS;
  int16_t action;

  if (step >= ACQ_N_STEPS)
  {
    return 0U;
  }
  action = acqAction[step];
  Motor_SetDutyCycle((acq_motor == MOTOR_RIGHT) ? action : 0, (acq_motor == MOTOR_LEFT) ? action : 0);
  motorHallUpdate();
  sprintf(pData, "AA,%5lu,%2lu,%3d,%4lu,%7ld,%7ld\r\n", (unsigned long)tick, (unsigned long)(step + 1U),
          (int)action, (unsigned long)g_adc_raw,
          (long)motorHallCounts(MOTOR_RIGHT), (long)motorHallCounts(MOTOR_LEFT));
  uartSendDma(pData, (uint16_t)strlen(pData));
  return 1U;
}

/**
  * @brief  End of the acquisition run (sequence over or B1): both motors to
  *         action 0, ESCs still armed, then the stop line with the count of
  *         dropped lines.
  */
static void acquisitionStop(void)
{
  Motor_SetDutyCycle(0, 0);
  uartStopLine();
}
#endif

#if APP_MODE == APP_ENCODER_GT
/**
  * @brief  One 10 ms tick of the encoder ground-truth run: the right motor
  *         holds action 150 and the arm encoder (TIM5) counts stream, one
  *         line per tick.
  */
static void encoderGroundTruthTick(void)
{
  int32_t counts = (int32_t)__HAL_TIM_GET_COUNTER(&htim5);

  Motor_SetDutyCycle(150, 0);
  sprintf(pData, "%8ld\r\n", counts);
  uartSendDma(pData, 10);
}
#endif

#if APP_MODE == APP_PID_CONTROL
/**
  * @brief  Clamp a control action to [PID_IDLE_ACTION, PID_MAX_ACTION] and
  *         round it: the motors never stop while the controller runs.
  */
static int16_t clampAction(float action)
{
  if (action < (float)PID_IDLE_ACTION)
  {
    return PID_IDLE_ACTION;
  }
  if (action > (float)PID_MAX_ACTION)
  {
    return PID_MAX_ACTION;
  }
  return (int16_t)(action + 0.5f);
}

/**
  * @brief  One 10 ms tick of the arm angle controller (PID): the counter is
  *         read once, the error is computed in the loop sign given by
  *         PID_DIRECTION, ctrl->step() gives u, and the motors are driven
  *         differentially around PID_BASE_ACTION, each clamped to
  *         [PID_IDLE_ACTION, PID_MAX_ACTION]. Every PID_TELEMETRY_DIV ticks
  *         one line "<mode>,tick,angle,error,P,I,D,u" streams: mode P
  *         (positional), V (incremental) or A (course structure); tick since
  *         engagement (10 ms each, so a lost line shows as a gap); angle and
  *         error in tenths of a degree (error in the loop sign frame); P, I,
  *         D the three terms in action units for the positional form, the
  *         three components of du in hundredths of action for the other two;
  *         u the saturated controller output in action units. Integers only,
  *         about 41 bytes (3.6 ms of UART, one per 10 ms tick), sent by DMA
  *         (uartSendDma): the tick pays only the sprintf.
  * @param  tick 10 ms tick counter since the run started (no HAL_GetTick).
  */
static void pidControlTick(uint32_t tick)
{
  int32_t counts = (int32_t)__HAL_TIM_GET_COUNTER(&htim5);
  float angle_deg = countsToDeg(counts);
  float error_deg = (float)PID_DIRECTION * (pidSaturateRef(PID_SETPOINT_DEG) - angle_deg);
  float u = ctrl->step(ctrl, error_deg, angle_deg);
  int16_t right = clampAction((float)PID_BASE_ACTION + u);
  int16_t left = clampAction((float)PID_BASE_ACTION - u);

  Motor_SetDutyCycle(right, left);
  if ((tick % PID_TELEMETRY_DIV) == 0U)
  {
    float scale = ctrl->tel_scale;

    sprintf(pData, "%c,%5lu,%5d,%5d,%4d,%4d,%4d,%4d\r\n", ctrl->tag, (unsigned long)tick,
            (int)(angle_deg * 10.0f), (int)(error_deg * 10.0f),
            (int)(ctrl->tel_p * scale), (int)(ctrl->tel_i * scale), (int)(ctrl->tel_d * scale),
            (int)u);
    uartSendDma(pData, (uint16_t)strlen(pData));
  }
}

/**
  * @brief  Stop the controller: both actions to 0 and the TIM1 outputs
  *         disabled (no pulses, motors off), then the stop line with the
  *         count of dropped telemetry lines. The loop goes on as heartbeat.
  */
static void pidControlStop(void)
{
  Motor_SetDutyCycle(0, 0);
  HAL_TIMEx_PWMN_Stop(&htim1, TIM_CHANNEL_1);
  HAL_TIMEx_PWMN_Stop(&htim1, TIM_CHANNEL_2);
  uartStopLine();
}
#endif

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
static void MX_GPIO_Init(void);
static void MX_DMA_Init(void);
static void MX_TIM1_Init(void);
static void MX_USART2_UART_Init(void);
static void MX_ADC1_Init(void);
static void MX_I2C1_Init(void);
static void MX_TIM2_Init(void);
static void MX_TIM3_Init(void);
static void MX_TIM4_Init(void);
static void MX_TIM5_Init(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */

  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_TIM1_Init();
  MX_USART2_UART_Init();
  MX_ADC1_Init();
  MX_I2C1_Init();
  MX_TIM2_Init();
  MX_TIM3_Init();
  MX_TIM4_Init();
  MX_TIM5_Init();
  /* USER CODE BEGIN 2 */
  /* Encoders: TIM3/TIM4 motors, TIM5 arm - free quadrature counting. */
   HAL_TIM_Encoder_Start(&htim3, TIM_CHANNEL_ALL);
   HAL_TIM_Encoder_Start(&htim4, TIM_CHANNEL_ALL);
   HAL_TIM_Encoder_Start(&htim5, TIM_CHANNEL_ALL);
   Motor_SetDutyCycle(0, 0);
   HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
   HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2);
   /* ADC1 in interrupt mode, triggered by TIM2_TRGO. With ContinuousConvMode =
   * DISABLE, each TIM2 trigger event produces exactly ONE conversion; the ADC
   * stays armed (ADON enabled) waiting for the next trigger, with no need to
   * call HAL_ADC_Start_IT() again each time:*/
   HAL_ADC_Start_IT(&hadc1);
   /* TIM2 paces the control loop: update interrupt every 10 ms
   * (80 MHz / (79+1) = 1 MHz ; 1 MHz / (9999+1) = 100 Hz):*/
   HAL_TIM_Base_Start_IT(&htim2);

   blink_led(50, 20);
#if MENU_TEMP
   /* TEMP(menu): DELETE before V2. B1 opens the menu; after it the outputs
    * are re-enabled at action 0 so the ESCs can be powered and armed. */
   uartPrintLine("Pronta. Botao abre menu.");
   wait_user();
   uartFlushInput();
   menuRun();
   Motor_SetDutyCycle(0, 0);
   HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_1);
   HAL_TIMEx_PWMN_Start(&htim1, TIM_CHANNEL_2);
   uartPrintLine("Ligue os ESCs, bips, botao continua.");
#endif
   wait_user();
#if APP_MODE == APP_ENCODER_GT
   /* Arm at the reference: zero the arm encoder; B1 starts the run after 2 s. */
   __HAL_TIM_SET_COUNTER(&htim5, 0U);
   blink_led(20, 50);
   wait_user();
   HAL_Delay(2000);
#endif
#if APP_MODE == APP_ACQUISITION
   /* Run header, once, blocking (still setup): which motor the sequence
    * drives. The Hall counts start from zero at tick 0. */
   uartPrintLine((acq_motor == MOTOR_LEFT) ? "HA,L" : "HA,R");
   motorHallReset();
#endif
#if APP_MODE == APP_PID_CONTROL
   /* ESCs powered and armed before the first B1. Encoder: arm at -45, B1,
    * at +45, B1 (encoderCalibrate). Release the arm; the next B1 starts the
    * controller and another one stops it. */
   encoderCalibrate();
   blink_led(20, 50);
   wait_user();
   ctrl->reset(ctrl, armAngleDeg());  /* engagement: state zeroed, angle sampled for D */
   /* Run header, once, blocking (still setup): the log carries the form and
    * the constants of this build. Integers: gains x1000, Ts in ms, dpc x10000
    * (as in the C line), actions in per mil, setpoint in tenths of a degree. */
   sprintf(pData, "H,%c,%ld,%ld,%ld,%d,%ld,%d,%d,%d\r\n", ctrl->tag,
           (long)(PID_KP * 1000.0f), (long)(PID_KI * 1000.0f), (long)(PID_KD * 1000.0f),
           (int)(PID_TS_S * 1000.0f), (long)(encoderDegPerCount() * 10000.0f),
           (int)PID_BASE_ACTION, (int)PID_MAX_ACTION, (int)(PID_SETPOINT_DEG * 10.0f));
   uartPrint(pData);
#endif
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
#if (APP_MODE == APP_PID_CONTROL) || (APP_MODE == APP_ACQUISITION)
  uint32_t tick = 0U;
  uint8_t running = 1U;
#endif
  /* TIM2 and the ADC tick during the whole setup, so both flags may be stale
   * here: clear them (ADC first, so a TIM2 edge in between costs at most one
   * unwaited ADC sample) and let the next TIM2 edge start tick 0. A stale
   * flag_control ran tick 0 at once and tick 1 found the DMA still sending
   * tick 0 (gap 0 -> 2 and stop,1 in the 2026-10-21 runs). */
  flag_adc = 0;
  flag_control = 0;
  while (1)
  {
     /* Paced by the TIM2 tick and the ADC sample it triggers. LD2 toggles at
      * each tick. Console lines go out by DMA (uartSendDma), so a line costs
      * the tick only its sprintf; they stay short anyway so that a transfer
      * always ends before the next line is due (41 chars = 3.6 ms at 115200). */
     if (flag_control)
     {
        flag_control = 0;
        HAL_GPIO_TogglePin(LD2_GPIO_Port, LD2_Pin);
        while(!flag_adc);
        flag_adc = 0;
#if APP_MODE == APP_ENCODER_GT
        encoderGroundTruthTick();
#elif APP_MODE == APP_PID_CONTROL
        if (running)
        {
          if (flag_button)
          {
            flag_button = 0;
            running = 0U;
            pidControlStop();
          }
          else
          {
            pidControlTick(tick++);
          }
        }
#else
        if (running)
        {
          if (flag_button)
          {
            flag_button = 0;   /* B1 aborts the sequence */
            running = 0U;
            acquisitionStop();
          }
          else if (!acquisitionTick(tick++))
          {
            running = 0U;
            acquisitionStop();
          }
        }
#endif
     }

    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE2);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_BYPASS;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 4;
  RCC_OscInitStruct.PLL.PLLN = 80;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 7;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_2) != HAL_OK)
  {
    Error_Handler();
  }
}

/**
  * @brief ADC1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_ADC1_Init(void)
{

  /* USER CODE BEGIN ADC1_Init 0 */

  /* USER CODE END ADC1_Init 0 */

  ADC_ChannelConfTypeDef sConfig = {0};

  /* USER CODE BEGIN ADC1_Init 1 */

  /* USER CODE END ADC1_Init 1 */

  /** Configure the global features of the ADC (Clock, Resolution, Data Alignment and number of conversion)
  */
  hadc1.Instance = ADC1;
  hadc1.Init.ClockPrescaler = ADC_CLOCK_SYNC_PCLK_DIV4;
  hadc1.Init.Resolution = ADC_RESOLUTION_12B;
  hadc1.Init.ScanConvMode = DISABLE;
  hadc1.Init.ContinuousConvMode = DISABLE;
  hadc1.Init.DiscontinuousConvMode = DISABLE;
  hadc1.Init.ExternalTrigConvEdge = ADC_EXTERNALTRIGCONVEDGE_RISING;
  hadc1.Init.ExternalTrigConv = ADC_EXTERNALTRIGCONV_T2_TRGO;
  hadc1.Init.DataAlign = ADC_DATAALIGN_RIGHT;
  hadc1.Init.NbrOfConversion = 1;
  hadc1.Init.DMAContinuousRequests = DISABLE;
  hadc1.Init.EOCSelection = ADC_EOC_SEQ_CONV;
  if (HAL_ADC_Init(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  /** Configure for the selected ADC regular channel its corresponding rank in the sequencer and its sample time.
  */
  sConfig.Channel = ADC_CHANNEL_15;
  sConfig.Rank = 1;
  sConfig.SamplingTime = ADC_SAMPLETIME_56CYCLES;
  if (HAL_ADC_ConfigChannel(&hadc1, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN ADC1_Init 2 */

  /* USER CODE END ADC1_Init 2 */

}

/**
  * @brief I2C1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_I2C1_Init(void)
{

  /* USER CODE BEGIN I2C1_Init 0 */

  /* USER CODE END I2C1_Init 0 */

  /* USER CODE BEGIN I2C1_Init 1 */

  /* USER CODE END I2C1_Init 1 */
  hi2c1.Instance = I2C1;
  hi2c1.Init.ClockSpeed = 400000;
  hi2c1.Init.DutyCycle = I2C_DUTYCYCLE_2;
  hi2c1.Init.OwnAddress1 = 0;
  hi2c1.Init.AddressingMode = I2C_ADDRESSINGMODE_7BIT;
  hi2c1.Init.DualAddressMode = I2C_DUALADDRESS_DISABLE;
  hi2c1.Init.OwnAddress2 = 0;
  hi2c1.Init.GeneralCallMode = I2C_GENERALCALL_DISABLE;
  hi2c1.Init.NoStretchMode = I2C_NOSTRETCH_DISABLE;
  if (HAL_I2C_Init(&hi2c1) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN I2C1_Init 2 */

  /* USER CODE END I2C1_Init 2 */

}

/**
  * @brief TIM1 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM1_Init(void)
{

  /* USER CODE BEGIN TIM1_Init 0 */

  /* USER CODE END TIM1_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};
  TIM_OC_InitTypeDef sConfigOC = {0};
  TIM_BreakDeadTimeConfigTypeDef sBreakDeadTimeConfig = {0};

  /* USER CODE BEGIN TIM1_Init 1 */

  /* USER CODE END TIM1_Init 1 */
  htim1.Instance = TIM1;
  htim1.Init.Prescaler = 79;
  htim1.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim1.Init.Period = 9999;
  htim1.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim1.Init.RepetitionCounter = 0;
  htim1.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim1, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  if (HAL_TIM_PWM_Init(&htim1) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim1, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.OCMode = TIM_OCMODE_PWM1;
  sConfigOC.Pulse = 500;
  sConfigOC.OCPolarity = TIM_OCPOLARITY_HIGH;
  sConfigOC.OCNPolarity = TIM_OCNPOLARITY_HIGH;
  sConfigOC.OCFastMode = TIM_OCFAST_DISABLE;
  sConfigOC.OCIdleState = TIM_OCIDLESTATE_RESET;
  sConfigOC.OCNIdleState = TIM_OCNIDLESTATE_RESET;
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_1) != HAL_OK)
  {
    Error_Handler();
  }
  sConfigOC.Pulse = 400;
  if (HAL_TIM_PWM_ConfigChannel(&htim1, &sConfigOC, TIM_CHANNEL_2) != HAL_OK)
  {
    Error_Handler();
  }
  sBreakDeadTimeConfig.OffStateRunMode = TIM_OSSR_DISABLE;
  sBreakDeadTimeConfig.OffStateIDLEMode = TIM_OSSI_DISABLE;
  sBreakDeadTimeConfig.LockLevel = TIM_LOCKLEVEL_OFF;
  sBreakDeadTimeConfig.DeadTime = 0;
  sBreakDeadTimeConfig.BreakState = TIM_BREAK_DISABLE;
  sBreakDeadTimeConfig.BreakPolarity = TIM_BREAKPOLARITY_HIGH;
  sBreakDeadTimeConfig.AutomaticOutput = TIM_AUTOMATICOUTPUT_DISABLE;
  if (HAL_TIMEx_ConfigBreakDeadTime(&htim1, &sBreakDeadTimeConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM1_Init 2 */

  /* USER CODE END TIM1_Init 2 */
  HAL_TIM_MspPostInit(&htim1);

}

/**
  * @brief TIM2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM2_Init(void)
{

  /* USER CODE BEGIN TIM2_Init 0 */

  /* USER CODE END TIM2_Init 0 */

  TIM_ClockConfigTypeDef sClockSourceConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM2_Init 1 */

  /* USER CODE END TIM2_Init 1 */
  htim2.Instance = TIM2;
  htim2.Init.Prescaler = 79;
  htim2.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim2.Init.Period = 9999;
  htim2.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim2.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  if (HAL_TIM_Base_Init(&htim2) != HAL_OK)
  {
    Error_Handler();
  }
  sClockSourceConfig.ClockSource = TIM_CLOCKSOURCE_INTERNAL;
  if (HAL_TIM_ConfigClockSource(&htim2, &sClockSourceConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_UPDATE;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim2, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM2_Init 2 */

  /* USER CODE END TIM2_Init 2 */

}

/**
  * @brief TIM3 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM3_Init(void)
{

  /* USER CODE BEGIN TIM3_Init 0 */

  /* USER CODE END TIM3_Init 0 */

  TIM_Encoder_InitTypeDef sConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM3_Init 1 */

  /* USER CODE END TIM3_Init 1 */
  htim3.Instance = TIM3;
  htim3.Init.Prescaler = 0;
  htim3.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim3.Init.Period = 65535;
  htim3.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim3.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  sConfig.EncoderMode = TIM_ENCODERMODE_TI12;
  sConfig.IC1Polarity = TIM_ICPOLARITY_RISING;
  sConfig.IC1Selection = TIM_ICSELECTION_DIRECTTI;
  sConfig.IC1Prescaler = TIM_ICPSC_DIV1;
  sConfig.IC1Filter = 5;
  sConfig.IC2Polarity = TIM_ICPOLARITY_RISING;
  sConfig.IC2Selection = TIM_ICSELECTION_DIRECTTI;
  sConfig.IC2Prescaler = TIM_ICPSC_DIV1;
  sConfig.IC2Filter = 0;
  if (HAL_TIM_Encoder_Init(&htim3, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim3, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM3_Init 2 */

  /* USER CODE END TIM3_Init 2 */

}

/**
  * @brief TIM4 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM4_Init(void)
{

  /* USER CODE BEGIN TIM4_Init 0 */

  /* USER CODE END TIM4_Init 0 */

  TIM_Encoder_InitTypeDef sConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM4_Init 1 */

  /* USER CODE END TIM4_Init 1 */
  htim4.Instance = TIM4;
  htim4.Init.Prescaler = 0;
  htim4.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim4.Init.Period = 65535;
  htim4.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim4.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  sConfig.EncoderMode = TIM_ENCODERMODE_TI12;
  sConfig.IC1Polarity = TIM_ICPOLARITY_RISING;
  sConfig.IC1Selection = TIM_ICSELECTION_DIRECTTI;
  sConfig.IC1Prescaler = TIM_ICPSC_DIV1;
  sConfig.IC1Filter = 5;
  sConfig.IC2Polarity = TIM_ICPOLARITY_RISING;
  sConfig.IC2Selection = TIM_ICSELECTION_DIRECTTI;
  sConfig.IC2Prescaler = TIM_ICPSC_DIV1;
  sConfig.IC2Filter = 0;
  if (HAL_TIM_Encoder_Init(&htim4, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim4, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM4_Init 2 */

  /* USER CODE END TIM4_Init 2 */

}

/**
  * @brief TIM5 Initialization Function
  * @param None
  * @retval None
  */
static void MX_TIM5_Init(void)
{

  /* USER CODE BEGIN TIM5_Init 0 */

  /* USER CODE END TIM5_Init 0 */

  TIM_Encoder_InitTypeDef sConfig = {0};
  TIM_MasterConfigTypeDef sMasterConfig = {0};

  /* USER CODE BEGIN TIM5_Init 1 */

  /* USER CODE END TIM5_Init 1 */
  htim5.Instance = TIM5;
  htim5.Init.Prescaler = 0;
  htim5.Init.CounterMode = TIM_COUNTERMODE_UP;
  htim5.Init.Period = 4294967295;
  htim5.Init.ClockDivision = TIM_CLOCKDIVISION_DIV1;
  htim5.Init.AutoReloadPreload = TIM_AUTORELOAD_PRELOAD_DISABLE;
  sConfig.EncoderMode = TIM_ENCODERMODE_TI12;
  sConfig.IC1Polarity = TIM_ICPOLARITY_RISING;
  sConfig.IC1Selection = TIM_ICSELECTION_DIRECTTI;
  sConfig.IC1Prescaler = TIM_ICPSC_DIV1;
  sConfig.IC1Filter = 5;
  sConfig.IC2Polarity = TIM_ICPOLARITY_RISING;
  sConfig.IC2Selection = TIM_ICSELECTION_DIRECTTI;
  sConfig.IC2Prescaler = TIM_ICPSC_DIV1;
  sConfig.IC2Filter = 5;
  if (HAL_TIM_Encoder_Init(&htim5, &sConfig) != HAL_OK)
  {
    Error_Handler();
  }
  sMasterConfig.MasterOutputTrigger = TIM_TRGO_RESET;
  sMasterConfig.MasterSlaveMode = TIM_MASTERSLAVEMODE_DISABLE;
  if (HAL_TIMEx_MasterConfigSynchronization(&htim5, &sMasterConfig) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN TIM5_Init 2 */

  /* USER CODE END TIM5_Init 2 */

}

/**
  * @brief USART2 Initialization Function
  * @param None
  * @retval None
  */
static void MX_USART2_UART_Init(void)
{

  /* USER CODE BEGIN USART2_Init 0 */

  /* USER CODE END USART2_Init 0 */

  /* USER CODE BEGIN USART2_Init 1 */

  /* USER CODE END USART2_Init 1 */
  huart2.Instance = USART2;
  huart2.Init.BaudRate = 115200;
  huart2.Init.WordLength = UART_WORDLENGTH_8B;
  huart2.Init.StopBits = UART_STOPBITS_1;
  huart2.Init.Parity = UART_PARITY_NONE;
  huart2.Init.Mode = UART_MODE_TX_RX;
  huart2.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  huart2.Init.OverSampling = UART_OVERSAMPLING_16;
  if (HAL_UART_Init(&huart2) != HAL_OK)
  {
    Error_Handler();
  }
  /* USER CODE BEGIN USART2_Init 2 */

  /* USER CODE END USART2_Init 2 */

}

/**
  * Enable DMA controller clock
  */
static void MX_DMA_Init(void)
{

  /* DMA controller clock enable */
  __HAL_RCC_DMA1_CLK_ENABLE();

  /* DMA interrupt init */
  /* DMA1_Stream6_IRQn interrupt configuration */
  HAL_NVIC_SetPriority(DMA1_Stream6_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(DMA1_Stream6_IRQn);

}

/**
  * @brief GPIO Initialization Function
  * @param None
  * @retval None
  */
static void MX_GPIO_Init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct = {0};
  /* USER CODE BEGIN MX_GPIO_Init_1 */

  /* USER CODE END MX_GPIO_Init_1 */

  /* GPIO Ports Clock Enable */
  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOH_CLK_ENABLE();
  __HAL_RCC_GPIOA_CLK_ENABLE();
  __HAL_RCC_GPIOB_CLK_ENABLE();

  /*Configure GPIO pin Output Level */
  HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, GPIO_PIN_RESET);

  /*Configure GPIO pin : B1_Pin */
  GPIO_InitStruct.Pin = B1_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_IT_FALLING;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  HAL_GPIO_Init(B1_GPIO_Port, &GPIO_InitStruct);

  /*Configure GPIO pin : LD2_Pin */
  GPIO_InitStruct.Pin = LD2_Pin;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
  GPIO_InitStruct.Pull = GPIO_NOPULL;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(LD2_GPIO_Port, &GPIO_InitStruct);

  /* EXTI interrupt init*/
  HAL_NVIC_SetPriority(EXTI15_10_IRQn, 0, 0);
  HAL_NVIC_EnableIRQ(EXTI15_10_IRQn);

  /* USER CODE BEGIN MX_GPIO_Init_2 */

  /* USER CODE END MX_GPIO_Init_2 */
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  TIM1->BDTR &= ~TIM_BDTR_MOE; /* kill motor output before spinning forever */
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
