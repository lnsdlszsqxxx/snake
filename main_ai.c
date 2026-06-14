#include <8051.h>
#include <stdlib.h>
#include "bfs_ai.h"
 
// --- 硬件引脚定义 ---
__sbit __at(0xB4) keyL; 
__sbit __at(0xB5) keyU; 
__sbit __at(0xB6) keyD; 
__sbit __at(0xB7) keyR; 
__sbit __at(0xA0) LED; 

// --- 全局变量 (由 AI 管理, in bfs_ai.h) ---

// --- 函数声明 ---
void delay(unsigned int t);
void Timer0_Init(void);
void update_display_buffer(void);
void randfood(void);
void init(void);
void snake_update(void);
void win(void);

// --- 延时函数 ---
void delay(unsigned int t) {
    unsigned int i, j;
    for(i = 0; i < t; i++)
        for(j = 0; j < 110; j++);
}

// --- 定时器初始化 ---
void Timer0_Init(void) {
    TMOD &= 0xF0;
    TMOD |= 0x01;
    TH0 = 0xF8;
    TL0 = 0xCD;
    ET0 = 1;
    TR0 = 1;
    EA = 1;
}

// --- 显示缓冲区更新 ---
void update_display_buffer(void) {
    unsigned char i;
    for(i = 0; i < 8; i++) display_buffer[i] = 0;
    
    // 绘制蛇身
    for(i = 0; i < snake_len; i++){
        if(snake_x[i] < 8 && snake_y[i] < 8){
            display_buffer[snake_y[i]] |= (0x01 << snake_x[i]);
        }
    }
    // 绘制食物
    if(foodx < 8 && foody < 8)
        display_buffer[foody] |= (0x01 << foodx);
}

// --- 定时器中断 ---
void timer0_isr(void) __interrupt(1) {
    TH0 = 0xF8;
    TL0 = 0xCD;
    
    P0 = 0x00;
    P1 = 0xFF;
    
    P0 = display_buffer[current_row];
    P1 = ~(0x01 << current_row);
    
    current_row++;
    if(current_row >= 8) current_row = 0;
    
    tick_count++;
}

// --- 随机食物生成 ---
void randfood(void){
    unsigned char i;
    do{
        food_on_snake = 0;
        srand(TH0*256+TL0+1);
        foodx = rand() % 8;
        foody = rand() % 8;
        
        for(i = 0; i < snake_len; i++){
            if(foodx == snake_x[i] && foody == snake_y[i]) {
                food_on_snake = 1;
                break;
            }
        }
    } while(food_on_snake);
}

// --- 游戏初始化 ---
void init(void){
    snake_len = 2;
    snake_x[0] = 1; snake_y[0] = 0;
    snake_x[1] = 0; snake_y[1] = 0;
    dir = 4; 
    gameover = 0;
    speed = 50; // 重置速度
    randfood();
    tick_count = 0;
}

// --- 蛇更新逻辑 ---
void snake_update(void){
    unsigned char i;
    
    // 身体跟随
    for(i = snake_len - 1; i > 0; i--){
        snake_x[i] = snake_x[i-1];
        snake_y[i] = snake_y[i-1];
    }
    
    // 头部移动
    if(dir == 1) snake_y[0]--; 
    if(dir == 2) snake_y[0]++; 
    if(dir == 3) snake_x[0]--; 
    if(dir == 4) snake_x[0]++; 

    // 撞墙检测
    if (snake_x[0] > 7 || snake_y[0] > 7) {
        gameover = 1;
        return;
    }
    
    // 咬身检测 (从第4节开始，避免误判转弯)
    for (i = 4; i < snake_len; i++) {
        if (snake_x[0] == snake_x[i] && snake_y[0] == snake_y[i]) {
            gameover = 1;
            return;
        }
    }
    
    // 吃食物
    if(snake_x[0] == foodx && snake_y[0] == foody) {
        if(snake_len < maxLen){
            snake_x[snake_len] = snake_x[snake_len-1];
            snake_y[snake_len] = snake_y[snake_len-1];
            snake_len++;
        }

        speed--; 
        
        randfood();
    }
}

// --- 通关动画 ---
void win(void) {
  __xdata  unsigned char heart_small[8] = {0x00, 0x00, 0x24, 0x7E, 0x3C, 0x18, 0x00, 0x00};
  __xdata  unsigned char heart_big[8] = {0x00, 0x66, 0xFF, 0xFF, 0x7E, 0x3C, 0x18, 0x00};
    unsigned char i;
    unsigned int t;

    EA = 0;
    while(1) {
        // 小爱心
        t = 0;
        while (t < 800) {
            for (i = 0; i < 8; i++) {
                P1 = 0xFF;
                P0 = heart_small[i];
                P1 = ~(0x01 << i);
                delay(1);
                t++;
            }
        }
        // 大爱心
        t = 0;
        while (t < 800) {
            for (i = 0; i < 8; i++) {
                P1 = 0xFF;
                P0 = heart_big[i];
                P1 = ~(0x01 << i);
                delay(1);
                t++;
            }
        }
    }
}

// --- 主循环 ---
void main(void) {
    LED = 0;
    Timer0_Init();
    init();
    update_display_buffer();
    delay(200);
    
    while(1){
        if(tick_count >= speed && !gameover){
            tick_count = 0;
            dir = ai_get_next_dir(); // 调用 AI
            snake_update();
            update_display_buffer();
        } else if(gameover){
            LED = !LED;
            delay(200);
            if (keyU == 0 || keyD == 0 || keyL == 0 || keyR == 0) {
                init();
                update_display_buffer();
                delay(200);
                LED = 1;
            }
        }
        
        // 通关条件：当速度足够快 (吃掉约70个食物)
        if(speed < 20){ 
            win();
        }
    }
}
