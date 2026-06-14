#include <8051.h> 
#include <stdlib.h> //for rand()

__sbit __at(0xB4) keyL; //P3_4
__sbit __at(0xB5) keyU; //P3_5
__sbit __at(0xB6) keyD; //P3_6
__sbit __at(0xB7) keyR; //P3_7
__sbit __at(0xA0) LED;  //P2_0

#define maxLen 20

//global 
unsigned char snake_x[maxLen];
unsigned char snake_y[maxLen];
unsigned char snake_len; // current length
			 //
unsigned char dir; //current directory
unsigned char gameover; //0=running, 1=over

unsigned foodx, foody;
unsigned food_on_snake;
unsigned speed=120;

// 【核心新增】显存缓冲区 & 扫描控制变量
unsigned char display_buffer[8] = {0}; // 对应8行，每个字节代表该行的亮灯情况
unsigned char current_row = 0;         // 当前正在扫描的行号 (0-7)
unsigned int tick_count = 0;           // 用于控制蛇的移动速度

// 自定义毫秒级延时函数（基于11.0592MHz或12MHz晶振的近似值）
void delay(unsigned int t)
{
    unsigned int i, j;
    for(i = 0; i < t; i++)
        for(j = 0; j < 110; j++); // 通过嵌套循环消耗CPU时间来实现延时
}

// 初始化定时器0，用于产生约2ms的中断（以12MHz晶振为例）
void Timer0_Init(void) {
    TMOD &= 0xF0;  // 设置定时器模式
    TMOD |= 0x01;  // 模式1：16位定时器
    TH0 = 0xF8;    // 赋初值，定时约2ms
    TL0 = 0xCD;
    ET0 = 1;       // 开启定时器0中断
    TR0 = 1;       // 启动定时器0
    EA = 1;        // 开启总中断
}

// 【核心新增】将蛇的坐标转化为显存数据（只在主循环中偶尔调用）
void update_display_buffer(void) {
    unsigned char i;
    // 先清空显存
    for(i = 0; i < 8; i++) display_buffer[i] = 0;

    // 根据蛇的坐标点亮对应的位
    for(i = 0; i < snake_len; i++){
        if(snake_x[i] < 8 && snake_y[i] < 8){
            display_buffer[snake_y[i]] |= (0x01 << snake_x[i]);
        }
    }
    
    //绘制食物
    display_buffer[foody] |= (0x01<<foodx);

}

// 【核心新增】定时器0中断服务程序：负责极速刷新LED，消除闪烁
void timer0_isr(void) __interrupt(1) {
    // 重载定时器初值
    TH0 = 0xF8;
    TL0 = 0xCD;

    // 1. 消隐：先把所有行关掉，防止上一行的残影带到下一行
    P0 = 0x00;
    P1 = 0xFF;

    // 2. 输出当前行的数据
    P0 = display_buffer[current_row];      // 输出列数据（假设P0接列，高电平亮）
    P1 = ~(0x01 << current_row);           // 选中当前行（假设P1接行，低电平选中）

    // 3. 切换到下一行（0-7循环）
    current_row++;
    if(current_row >= 8) current_row = 0;

    // 4. 计时器累加，用于控制游戏逻辑的速度
    tick_count++;
}

void randfood(void){
unsigned char i;

do{
food_on_snake=0;
srand(TH0*256+TL0); //用定时器作为种子
foodx=rand()%8;
foody=rand()%8;

for(i=0;i<snake_len;i++){
	if(foodx==snake_x[i] && foody==snake_y[i]) {
		food_on_snake=1;
		break;
	}
}
}while(food_on_snake);

return;
}


void init(void){
snake_len=2; //初始长度为2
snake_x[0]=1; 
snake_y[0]=0;
snake_x[1]=0;
snake_y[1]=0;
dir=4; //right
gameover=0;

randfood();

}


void snake_update(void){
unsigned char i;

//update body
for(i=snake_len-1;i>0;i--){
	snake_x[i]=snake_x[i-1];
	snake_y[i]=snake_y[i-1];
}

//update head
if(dir==1) snake_y[0]--; //up
if(dir==2) snake_y[0]++; //down
if(dir==3) snake_x[0]--; //left
if(dir==4) snake_x[0]++; //right

// 碰撞检测：撞墙
if (snake_x[0] > 7 || snake_y[0] > 7) {
    gameover=1; 
    return;
}

// 碰撞检测：咬到自己
for (i = 4; i < snake_len; i++) {
    if (snake_x[0] == snake_x[i] && snake_y[0] == snake_y[i]) {
	gameover=1;
        return;
    }
}

//eat food
if(snake_x[0]==foodx && snake_y[0]==foody) {
	if(snake_len<maxLen){
		snake_x[snake_len]=snake_x[snake_len-1];
		snake_y[snake_len]=snake_y[snake_len-1];
		snake_len++;
	}

	speed--; 
	randfood();
}


}

// 扫描按键
void key_scan(void) {
	if(keyU==0 && dir!=2) dir=1;
	if(keyD==0 && dir!=1) dir=2;
	if(keyL==0 && dir!=4) dir=3;
	if(keyR==0 && dir!=3) dir=4;
}

void win(void) {
    unsigned char heart_small[8] = {0x00, 0x00, 0x24, 0x7E, 0x3C, 0x18, 0x00, 0x00};
    unsigned char heart_big[8]   = {0x00, 0x66, 0xFF, 0xFF, 0x7E, 0x3C, 0x18, 0x00};
    unsigned char i;
    unsigned int t;

    //不需要2ms刷新屏幕了，否则会有鬼影
    EA = 0; //关掉中断器
    
    while(1) {

        // 显示小爱心
        t = 0;
        while (t < 800) {
            for (i = 0; i < 8; i++) {
		P1 = 0xFF;           // 1. 先关行
                P0 = heart_small[i];      // 输出小爱心的列数据
                P1 = ~(0x01 << i);        // 选中当前行
                unsigned char j;
                for(j = 0; j < 50; j++);
            }
            t++;
        }

        // 显示大爱心
        t = 0;
        while (t < 800) {
            for (i = 0; i < 8; i++) {
		P1 = 0xFF;           // 1. 先关行
                P0 = heart_big[i];      // 输出大爱心的列数据
                P1 = ~(0x01 << i);      // 选中当前行
                unsigned char j;
                for(j = 0; j < 50; j++);
            }
            t++;
        }
    }
}

void main(void) {
	LED=0;
	Timer0_Init();
	init();
	update_display_buffer();
	delay(200);

	while(1){
	// 只有在定时器计数达到一定值时（比如每100个中断，约200ms），才更新一次蛇的位置
        if(tick_count >= speed && !gameover){
		tick_count=0;
		key_scan();
		snake_update();
		update_display_buffer();
        }else if(gameover){
		LED=!LED;
		delay(200);
	        if (keyU==0 || keyD==0 || keyL==0 || keyR==0) {
                init();
		update_display_buffer();
		delay(200);
		LED=0;
                }
	}

	//通关条件
	if(speed<20){
		win();
	}
	}

}
