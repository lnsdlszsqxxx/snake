#ifndef __BFS_AI_H__
#define __BFS_AI_H__

#define maxLen 14

// 统一在这里定义全局变量
__xdata unsigned char snake_x[maxLen];
__xdata unsigned char snake_y[maxLen];
unsigned char snake_len;
unsigned char dir;
unsigned char foodx, foody;
unsigned char food_on_snake;
unsigned char speed;

unsigned char gameover;
unsigned int tick_count = 0;

// --- 显示相关 ---
__xdata unsigned char display_buffer[8] = {0};
unsigned char current_row = 0;


// 2. 常量定义
#define DIR_UP    1
#define DIR_DOWN  2
#define DIR_LEFT  3
#define DIR_RIGHT 4

// 【优化】将大数组移到 XDATA (外部RAM)，节省宝贵的内部RAM
// 队列和父节点路径数组非常大，不能放在内部RAM
__xdata unsigned char bfs_queue[64];        // BFS队列
__xdata unsigned char bfs_parent_dir[64];  // 路径回溯数组

// 小数组可以留在内部RAM (DSEG) 做掩码
static unsigned char bfs_grid[8]; 

// 3. 辅助宏
#define GRID_SET(x, y)   (bfs_grid[y] |= (0x01 << (x)))
#define GRID_CLR(x, y)   (bfs_grid[y] &= ~(0x01 << (x)))
#define GRID_CHK(x, y)   (bfs_grid[y] & (0x01 << (x)))

/**
 * @brief BFS搜索核心函数
 * @note 使用 xdata 修饰的变量，避免占用过多内部RAM
 */
static unsigned char bfs_search(unsigned char start_x, unsigned char start_y, 
                                unsigned char target_x, unsigned char target_y) {
    // 使用 int 作为索引，消除 overflow 警告
    int head = 0, tail = 0;
    unsigned char cx, cy, nx, ny, idx;
    
    // --- 1. 初始化网格 ---
    // 清空网格掩码
    for(idx = 0; idx < 8; idx++) bfs_grid[idx] = 0;
    
    // 标记蛇身（除了蛇尾，因为移动后会空出）
    // 【修复】增加 i < snake_len 保护，防止数组越界
    for(idx = 0; idx < snake_len - 1 && idx < maxLen; idx++) {
        if(snake_x[idx] < 8 && snake_y[idx] < 8) {
            GRID_SET(snake_x[idx], snake_y[idx]);
        }
    }
    
    // --- 2. 起点入队 ---
    // 检查起点合法性
    if(start_x >= 8 || start_y >= 8) return 0;
    
    unsigned char start_pos = (start_y << 3) | start_x;
    bfs_queue[tail++] = start_pos;
    
    // 标记起点已访问
    GRID_SET(start_x, start_y);
    // 父节点方向：0 表示无父节点
    bfs_parent_dir[start_pos] = 0; 

    // --- 3. BFS 主循环 ---
    while(head < tail) {
        unsigned char pos = bfs_queue[head++];
        cx = pos & 0x07;  // 提取 x 坐标
        cy = pos >> 3;    // 提取 y 坐标

        // 找到目标
        if(cx == target_x && cy == target_y) {
            // 回溯路径，找到第一步的方向
            unsigned char current_pos = pos;
            unsigned char pdir;
            
            // 循环回溯直到找到起点的直接子节点
            while(1) {
                pdir = bfs_parent_dir[current_pos];
                if(pdir == 0) break; // 到达起点
                
                // 根据方向推算父节点坐标
                unsigned char px = cx, py = cy;
                if(pdir == DIR_UP)    py = cy + 1;
                else if(pdir == DIR_DOWN)  py = cy - 1;
                else if(pdir == DIR_LEFT)  px = cx + 1;
                else if(pdir == DIR_RIGHT) px = cx - 1;

                // 如果父节点就是起点，返回方向
                if(px == start_x && py == start_y) {
                    return pdir;
                }
                // 继续向上回溯
                cx = px; cy = py;
                current_pos = (cy << 3) | cx;
            }
        }
        
        // --- 4. 扩展邻居 (上、下、左、右) ---
        // 使用有符号 char 防止负数溢出警告
        const unsigned char dx[4] = {0, 0, -1, 1};
        const unsigned char dy[4] = {-1, 1, 0, 0};
        const unsigned char dirs[4] = {DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT};
        
        for(idx = 0; idx < 4; idx++) {
            // 【修复】强制转换为 unsigned char 进行边界检查
            nx = (unsigned char)(cx + dx[idx]);
            ny = (unsigned char)(cy + dy[idx]);
            
            // 边界检查 & 碰撞检查
            if(nx < 8 && ny < 8 && !GRID_CHK(nx, ny)) {
                GRID_SET(nx, ny); // 标记已访问
                unsigned char new_pos = (ny << 3) | nx;
                bfs_queue[tail++] = new_pos;
                bfs_parent_dir[new_pos] = dirs[idx];
            }
        }
    }
    return 0; // 未找到路径
}

/**
 * @brief AI 决策接口
 * @return 下一步方向 (1-4)
 */
unsigned char ai_get_next_dir(void) {
    unsigned char next_dir;
    unsigned char sim_head_x, sim_head_y;
    
    // --- 策略 1: 寻找食物 ---
    next_dir = bfs_search(snake_x[0], snake_y[0], foodx, foody);
    
    if(next_dir != 0) {
        // 模拟走一步
        sim_head_x = snake_x[0]; sim_head_y = snake_y[0];
        if(next_dir == DIR_UP)    sim_head_y--;
        if(next_dir == DIR_DOWN)  sim_head_y++;
        if(next_dir == DIR_LEFT)  sim_head_x--;
        if(next_dir == DIR_RIGHT) sim_head_x++;
        
        // 安全检查：确保这步之后还能到达蛇尾
        // 【注意】这里传入的是模拟后的头部和当前的尾部
        if(bfs_search(sim_head_x, sim_head_y, snake_x[snake_len-1], snake_y[snake_len-1]) != 0) {
            return next_dir;
        }
    }

    // --- 策略 2: 追尾 (保命) ---
    next_dir = bfs_search(snake_x[0], snake_y[0], snake_x[snake_len-1], snake_y[snake_len-1]);
    if(next_dir != 0) return next_dir;
    
    // --- 策略 3: 随机找路 (绝境) ---
    const char dx[4] = {0, 0, -1, 1};
    const char dy[4] = {-1, 1, 0, 0};
    const unsigned char dirs[4] = {DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT};
    
    unsigned char i;
    for(i = 0; i < 4; i++) {
        unsigned char nx = (unsigned char)(snake_x[0] + dx[i]);
        unsigned char ny = (unsigned char)(snake_y[0] + dy[i]);
        
        // 检查是否撞墙或撞身
        if(nx < 8 && ny < 8) {
            unsigned char blocked = 0;
            // 检查是否撞到蛇身 (除了尾部，因为尾部会移动)
            // 【优化】只检查蛇身前段，减少计算量
            unsigned char check_len = snake_len - 1;
            if (check_len > 10) check_len = 10; // 只检查前10节，防止长蛇卡顿
            
            unsigned char j;
            for(j = 0; j < check_len; j++) {
                if(nx == snake_x[j] && ny == snake_y[j]) {
                    blocked = 1;
                    break;
                }
            }
            if(!blocked) return dirs[i];
        }
    }
    
    // --- 策略 4: 死亡 ---
    // 无路可走，返回当前方向 (等死)
    return dir; 
}

#endif
