/* ========================================
 *
 * Copyright YOUR COMPANY, THE YEAR
 * All Rights Reserved
 * UNPUBLISHED, LICENSED SOFTWARE.
 *
 * CONFIDENTIAL AND PROPRIETARY INFORMATION
 * WHICH IS THE PROPERTY OF your company.
 *
 * ========================================
*/
#include "project.h"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

#define MAX_PWM 750
#define WATCHDOG_MS 250

volatile uint32_t millis = 0;

// interrupts
CY_ISR(Tick_ISR)
{
    Timer_ReadStatusRegister();
    millis++;
}

// robot movement helpers
void setMotor(uint8_t motor, int16_t speed)
{
    uint8_t ina;
    uint8_t inb;
    uint16_t pwm;
    
    // clamp
    if (speed > MAX_PWM)
        speed = MAX_PWM;
    else if (speed < -MAX_PWM)
        speed = -MAX_PWM;
    
    // cw
    if (speed > 0) {
        ina = 1;
        inb = 0;
        pwm = speed;
    }
    // ccw
    else if (speed < 0)
    {
        ina = 0;
        inb = 1;
        pwm = -speed;
    }
    // stop
    else
    {
        ina = 0;
        inb = 0;
        pwm = 0;
    }
    
    // motor
    switch (motor)
    {
        case 1:
            PWM_1_WriteCompare(0);
            M1_INA_Write(ina);
            M1_INB_Write(inb);
            PWM_1_WriteCompare(pwm);
            break;
        case 2:
            PWM_2_WriteCompare(0);
            M2_INA_Write(ina);
            M2_INB_Write(inb);
            PWM_2_WriteCompare(pwm);
            break;
        case 3:
            PWM_3_WriteCompare(0);
            M3_INA_Write(ina);
            M3_INB_Write(inb);
            PWM_3_WriteCompare(pwm);
            break;
            
        default:
            break;
    }
}

// inverse kinematics
void moveRobot(float vx, float vy, float rot)
{
    float m1, m2, m3;
    float scale = 1.0f;
    
    m1 = vy + rot;
    m2 = -0.866025f*vx - 0.5f*vy + rot;
    m3 = 0.866025f*vx - 0.5f*vy + rot;
    
    // normalize
    if (fabsf(m1) > scale)
        scale = fabsf(m1);
    if (fabsf(m2) > scale)
        scale = fabsf(m2);
    if (fabsf(m3) > scale)
        scale = fabsf(m3);
        
    m1 /= scale;
    m2 /= scale;
    m3 /= scale;
    
    setMotor(1, (int16_t)(m1 * MAX_PWM));
    setMotor(2, (int16_t)(m2 * MAX_PWM));
    setMotor(3, (int16_t)(m3 * MAX_PWM));
}

int main(void)
{
    char rx_buf[80];
    uint8_t rx_len = 0;
    uint8_t overflow = 0;
    char c;
    
    char *name;
    char *arg;
    char *end;
    
    float values[3];
    uint8_t valid;
    uint8_t i;
    
    uint32_t last_rx_ms = 0;
    uint8_t moving = 0;
    
    CyGlobalIntEnable; /* Enable global interrupts. */
 
    UART_Start();
    
    PWM_1_Start();
    PWM_2_Start();
    PWM_3_Start();
    moveRobot(0, 0, 0);
    
    isr_tick_StartEx(Tick_ISR);
    Timer_Start();

    for(;;)
    {
        // XBEE 
        if (UART_GetRxBufferSize() > 0)
        {
            c = UART_GetChar();
            
            // emergency stop
            if (c == '!')
            {
                moveRobot(0, 0, 0);
                moving = 0;
                rx_len = 0;
                overflow = 1;
            }
            // command complete
            else if (c == '\n' || c == '\r')
            {
                if (rx_len > 0 && !overflow)
                {
                    rx_buf[rx_len] = '\0';
                    
                    name = strtok(rx_buf, " ");
                    valid = 0;
                    
                    if (name != NULL && strcmp(name, "move") == 0)
                    {
                        valid = 1;
                        
                        // extract vx, vy, rot
                        for (i = 0; i < 3; i++)
                        {
                            arg = strtok(NULL, " ");
                            if (arg == NULL)
                            {
                                valid = 0;
                                break;
                            }
                            
                            values[i] = (float)strtod(arg, &end);
                            
                            if (end == arg || *end != '\0' ||
                                !isfinite(values[i]) ||
                                fabsf(values[i]) > 1.0f)
                            {
                                valid = 0;
                                break;
                            }
                        }
                        
                        // reject extras
                        if (valid && strtok(NULL, " ") != NULL)
                            valid = 0;
                    }
                    
                    if (valid)
                    {
                        moveRobot(values[0], values[1], values[2]);
                        last_rx_ms = millis;
                        moving = (values[0] != 0 || values[1] != 1 ||
                                  values[2] != 0);
                    }
                }
                
                rx_len = 0;
                overflow = 0;
            }
            // command in progress
            else if (!overflow)
            {
                if (rx_len < sizeof(rx_buf) - 1)
                {
                    rx_buf[rx_len++] = c;
                }
                else
                {
                    overflow = 1;
                }
            }
            
            // watchdog to stop if key not pressed
            if (moving && (uint32_t)(millis - last_rx_ms) >= WATCHDOG_MS)
            {
                moveRobot(0, 0, 0);
                moving = 0;
            }
        }
    }
}

/* [] END OF FILE */
