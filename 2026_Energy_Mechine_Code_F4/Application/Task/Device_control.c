/**
 * @file Device_control.c
 * @brief 任务入口、初始化、遥控在线检查、离线处理、按顺序调用各模块
 */
#include "Device_control.h"
#include "CAN_receive.h"
#include "Motor.h"
#include "energy_game.h"
#include "motor_control.h"
#include "rc.h"
#include "remote_command.h"
#include "rp_math.h"
#include "score_display.h"

/* 默认 RTOS 任务每轮递增的共享时钟 */
float usTms;
float cnt_ms;
int ring_mode = 0;

void Device_control(void const *argument)
{
    /* USER CODE BEGIN Device_control */
    // 原初始化参数留档，旧版的 Kd 未参与计算。
    // PID_struct_init(&pid_spd[0], 12000, 5000, 18.0f, 0.2f, 0.015f);
    MotorSpeedControl_Init();

    Random_Number_Generate(); //打乱五片扇叶的顺序
    uint32_t last_time_tick = HAL_GetTick();
    /* Infinite loop */
    for (;;)
    {
        uint32_t now_time_tick = HAL_GetTick();
        float dt_s = (now_time_tick - last_time_tick) / 1000.0f; //ms转为s
        last_time_tick = now_time_tick; //计算这一轮实际间隔，单位秒，后面用于成绩计时

        rc_sensor_heart_beat(&rc);

        //=========离线处理
        if (RC_OFFLINE)
        {
            MotorSpeedControl_Reset();
            CAN_cmd_motor(0, 0, 0, 0);

            EnergyGame_RemoteOffline();
            ScoreDisplay_RemoteOffline();
        }

        //=========在线处理
        if (RC_ONLINE)
        {
            // 顺序影响本轮使用旧设置还是新设置

            //大小符流程、目标切换、成绩累计与复位
            EnergyGame_Step();

            MotorControl_UpdateSwitch();
            RemoteCommand_SelectGameMode();
            MotorControl_Step();

            //遥控切换模式
            RemoteCommand_UpdateMode();

            //成绩显示
            ScoreDisplay_Step(dt_s);
        }
        osDelay(5);
    }
    /* USER CODE END Device_control */
}
