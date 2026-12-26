#ifndef __LCD_H__   // 固定格式 XXXX 就是 xxxx.h 的大写
#define __LCD_H__   // 固定格式 XXXX 就是 xxxx.h 的大写
// 相关声明 宏定义,函数声明,类型声明等

#define	W	16		//	自己找的字符的宽度
#define	H	19		//	自己找的字符的高度

#define LCD_WIDTH  800
#define LCD_HEIGHT 480

/*
    lcd_init:   显示屏初始化(打开 + 映射)
    retval:     0 成功,-1 失败
*/
int lcd_init();

/*
    lcd_init:   显示屏清除工作(解映射 + 关闭)
*/
void lcd_end();

// 只在显示线程调用。默认直接绘制，启用后由 buffer_show 统一提交画面。
void buffer_enable(void);   // 从当前屏幕开始后台绘制
void buffer_disable(void);  // 恢复直接绘制，不提交未显示的画面
void buffer_point(int x, int y, int color);
void buffer_save(void);     // 保存当前画布为静态底图
void buffer_clear(void);    // 将静态底图复制回画布
void buffer_show(void);     // 画布 -> LCD

/*
	display_point:	在屏幕坐标为 (x,y) 的像素点显示颜色为 color
	@x:				像素点在显示屏横坐标
	@y:				像素点在显示屏纵坐标
	@color:			像素点待显示的颜色
*/
void display_point(int x,int y,int color);

// 保存屏幕内的一块矩形背景，最大 50×50 像素。仅由显示线程调用。
// 每次保存会替换上一块缓存，恢复时必须使用相同的坐标和尺寸。
void save_background(int x, int y, int w, int h);
void restore_background(int x, int y, int w, int h);

/*
	display_square:	在屏幕坐标(x0,y0)为 起点显示一个宽为 w,高为 h,颜色为 color的矩形
	@x0:			待显示矩形在显示屏起始横坐标
	@y0:			待显示矩形在显示屏起始纵坐标
	@w:				待显示矩形宽
	@h:				待显示矩形高
	@color:			待显示矩形的颜色	
*/
void display_square(int x0,int y0,int w,int h,int color);

/*
	display_circle:	在屏幕坐标(x0,y0)为圆心显示一个半径为 r,颜色为 color的圆
	@x0:			待显示圆圆心在显示屏起始横坐标
	@y0:			待显示圆圆心在显示屏起始纵坐标
	@r:				待显示圆的半径
	@color:			待显示圆的颜色	
*/
void display_circle(int x0,int y0,int r,int color);

/*
    display_char: 在坐标为(x0,y0)的位置开始显示一个颜色color宽w高h 的字符
    @x0: 		起始x轴坐标
    @y0: 		起始y轴坐标
    @w: 		字符的宽,通过软件获取到的宽度
    @h: 		字符的高,通过软件获取到的高度
    @name: 		保存显示规则的数组名
    @color: 	待显示的字符颜色
*/
void display_char(int x0,int y0,int w,int h,unsigned char *name,int color);

/*
    display_scroll: 从右向左循环显示 32×32 汉字，划过后恢复原始背景。
    @y0:    文字顶部纵坐标，范围 0~448
    @str:   UTF-8 字符串，未收录的字符留空，全未收录时返回
    @color: 文字颜色
    @speed: 每移动一像素的延时，单位微秒
    显示期间函数不会返回。请先初始化 LCD 并绘制静态背景。
*/
void display_scroll(int y0, const char *str, int color, int speed);

/*
    display_bmp: 在坐标为(x0,y0)的位置开始显示 BMP 图片
    @x0: 		起始x轴坐标
    @y0: 		起始y轴坐标
    @bmp_path:  BMP 图片的路径名
*/
void display_bmp(int x0,int y0,char *bmp_path);
void display_bmp_white(int x0,int y0,char *bmp_path);

void display_bmp_special(int x0,int y0,char *bmp_path);

/*
	display_num_3:	在坐标为(x0,y0)的位置开始显示一个颜色color 三位数 num
	@x0:		起始x轴坐标
	@y0:		起始y轴坐标
	@num:		待显示的三位数
	@color:		待显示的字符颜色
*/	
void display_num_3(int x0, int y0,int num,int color);



/*
	display_num_4:	在坐标为(x0,y0)的位置开始显示一个颜色color 4位数 num
	@x0:		起始x轴坐标
	@y0:		起始y轴坐标
	@num:		待显示的四位数
	@color:		待显示的字符颜色
*/	
void display_num_4(int x0, int y0,int num,int color);


void draw_cross(int cx,int cy,unsigned int color);
#endif              //  固定格式
