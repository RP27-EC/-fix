/**
 * @file remote_command.c
 * @brief 遥控输入转换为速度模式、颜色、测试和塌陷设置。
 */
#include "remote_command.h"
#include "../../../Common/energy_protocol.h"
#include "CAN_receive.h"
#include "Device_control.h"
#include "WS2812.h"
#include "control_state.h"
#include "rc.h"
#include "rp_config.h"
#include "score_display.h"

static void RemoteCommand_SetBoardMode(uint8_t mode)
{
    for (unsigned i = 0; i < ENERGY_BOARD_COUNT; ++i)
    {
        Board_Order_info[i].mode = mode;
    }
}

/* 两个摇杆选大小符is_small/big并请求复位Reset==1，随后按左拨杆选择大符单目或双目。 */
void RemoteCommand_SelectGameMode(void)
{
    if (CH0_VALUE <= -600 && CH1_VALUE >= 600) //摇杆组合切小符
    {
        ScoreDisplay_Reset();
        game_state.is_small = 1;
        game_state.is_big = 0;
        if (!game_state.Reset)
            game_state.Reset = 1;
    }
    if (CH2_VALUE >= 600 && CH3_VALUE >= 600) //摇杆组合切大符
    {
        ScoreDisplay_Reset();
        game_state.is_small = 0;
        game_state.is_big = 1;
        if (!game_state.Reset)
            game_state.Reset = 1;
    }

    // 大符上档走单目，中档和下档走双目。
    game_state.dual_target_enabled = !(game_state.is_big && SW1_UP);
}

/* 更新颜色（直接写入RGB）、训练/测试与塌陷配置（相关变量赋值） */
void RemoteCommand_UpdateMode(void)
{
    static uint8_t last_sw2 = 0xFF;
    uint8_t now_sw2 = rc.info->s2;

    //======================拨杆2变化时切颜色============================
    if (now_sw2 != last_sw2)
    {
        if (SW2_MID)
        {
            game_state.color = BLUE;
            WS_Write_R(0, 0, 60); // R标蓝
        }
        else if (SW2_UP)
        {
            WS_Write_R(60, 0, 0); // R标红
            game_state.color = RED;
        }
        last_sw2 = now_sw2;
    }

    //======================拨杆1变化时切模式============================
    // ============小符下档==============固定同一片叶片，供反复击打
    if (SW1_DOWN && game_state.is_small)
    {

        RemoteCommand_SetBoardMode(ENERGY_MODE_SINGLE_SCORE);
        //单片击打不进行，所以标志位advance_on_hit恒==0
        game_state.advance_on_hit = 0;
        game_state.timeout_enabled = 1;
    }
    else if (SW1_MID || (SW1_DOWN && game_state.is_big))
    { // 中档和大符下档都下发=============正常命中模式============

        RemoteCommand_SetBoardMode(ENERGY_MODE_NORMAL);
        game_state.advance_on_hit = 1;
        game_state.timeout_enabled = 1;
    }

    //======================左摇杆往下===========RGB测试fix_flag==1，其他不切换============================
    if (CH3_VALUE <= -600 && CH2_VALUE == 0 && ring_mode == all_ring) //左摇杆往下，RGB测试
    {
        RemoteCommand_SetBoardMode(ENERGY_MODE_RGB_TEST);
        game_state.fix_flag = 1;
    }
    else
    {
        game_state.fix_flag = 0;
    }

    //======================大符左摇杆======屏蔽环============================
    if (game_state.is_big)
    {
        if (CH3_VALUE <= -600 && CH2_VALUE <= -600)
        {
            ring_mode = most_ring; //左下屏蔽1-3
        }
        else if (CH3_VALUE >= 600 && CH2_VALUE <= -600)
        {
            ring_mode = all_ring; //左上正常
        }
        else if (CH3_VALUE <= -600 && CH2_VALUE >= 600)
        {
            ring_mode = few_ring; //右下屏蔽1-6
        }
    }
    else
    {
        ring_mode = all_ring;
    }

    //=====================大符上档和小符上档也赋值正常模式，具体选片在别的函数修改============================
    if (SW1_UP && game_state.is_big)
    { //大符上档
        RemoteCommand_SetBoardMode(ENERGY_MODE_NORMAL);
        game_state.timeout_enabled = 1;
        game_state.advance_on_hit = 1;
    }
    else
    {
        //不满足大符上档时设为双目
        game_state.dual_target_enabled = 1;
    }

    if (SW1_UP && game_state.is_small) //无限制一直亮直到你打中
    {                                  //小符上档
        RemoteCommand_SetBoardMode(ENERGY_MODE_NORMAL);
        //小符上档不进行超时检查，直到击中才推进目标
        game_state.timeout_enabled = 0;
        game_state.advance_on_hit = 1;
    }
}
