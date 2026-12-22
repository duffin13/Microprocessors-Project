#include <stm32f031x6.h>
#include "display.h"
#include "sound.h"
#include "musical_notes.h"
void initClock(void);
void initSysTick(void);
void SysTick_Handler(void);
void delay(volatile uint32_t dly);
void setupIO();
int isInside(uint16_t x1, uint16_t y1, uint16_t w, uint16_t h, uint16_t px, uint16_t py);
void enablePullUp(GPIO_TypeDef *Port, uint32_t BitNumber);
void pinMode(GPIO_TypeDef *Port, uint32_t BitNumber, uint32_t Mode);

volatile uint32_t milliseconds;

/* ---- game ---- */
#define TOP        22      // top of play area
#define HIT_Y      98      // hit line y
#define TRAVEL_MS  1500    // fall time
#define PERFECT_MS 90
#define GOOD_MS    180
#define TEXT_X     40      // judgement text
#define TEXT_Y     2
#define MIN_HZ     330     // lower notes go up octaves
#define MISS_X_MS 350      // red X time
#define OUTLINE   16648    // arrow outline (dark grey)

typedef struct { uint32_t t; uint8_t lane; uint16_t freq; } Note;

#include "song3.h"
#define MAX_NOTES 200      // RAM limit

#define NUM_NOTES (sizeof(song3) / sizeof(song3[0]))

static const uint8_t laneX[4] = {8, 36, 64, 92};

// Minecraft-style block arrows: 14x14 per lane (bevelled edges, speckled texture, dark outline)
static const uint8_t arrowArt[4][196] =    // 0 clear, 1 outline, 2 base, 3 light, 4 dark, 5 speckle
{
{0,0,0,0,0,1,1,1,0,0,0,0,0,0,0,0,0,0,1,1,3,1,0,0,0,0,0,0,0,0,0,1,1,3,4,1,0,0,0,0,0,0,0,0,1,1,3,2,4,1,0,0,0,0,0,0,0,1,1,3,2,2,4,1,1,1,1,1,1,1,1,1,3,5,2,2,2,3,3,3,3,3,3,1,1,3,2,2,2,2,5,2,2,2,2,2,4,1,1,3,2,5,2,2,2,2,2,5,2,2,4,1,1,1,3,2,2,2,5,4,4,4,4,4,4,1,0,1,1,3,2,2,4,1,1,1,1,1,1,1,0,0,1,1,3,2,4,1,0,0,0,0,0,0,0,0,0,1,1,3,4,1,0,0,0,0,0,0,0,0,0,0,1,1,3,1,0,0,0,0,0,0,0,0,0,0,0,1,1,1,0,0,0,0,0,0},
{0,0,0,0,1,1,1,1,1,1,0,0,0,0,0,0,0,0,1,3,3,3,3,1,0,0,0,0,0,0,0,0,1,3,5,2,4,1,0,0,0,0,0,0,0,0,1,3,2,2,4,1,0,0,0,0,0,0,0,0,1,3,5,2,4,1,0,0,0,0,0,0,0,0,1,3,2,2,4,1,0,0,0,0,1,1,1,1,1,3,5,2,4,1,1,1,1,1,1,3,3,3,3,2,2,2,2,3,3,3,3,1,1,1,3,2,2,2,5,2,2,2,2,4,1,1,0,1,1,3,2,2,2,2,2,5,4,1,1,0,0,0,1,1,3,2,5,2,2,4,1,1,0,0,0,0,0,1,1,3,2,2,4,1,1,0,0,0,0,0,0,0,1,1,3,4,1,1,0,0,0,0,0,0,0,0,0,1,1,1,1,0,0,0,0,0},
{0,0,0,0,0,1,1,1,1,0,0,0,0,0,0,0,0,0,1,1,3,3,1,1,0,0,0,0,0,0,0,1,1,3,5,2,3,1,1,0,0,0,0,0,1,1,3,2,2,2,2,3,1,1,0,0,0,1,1,3,2,2,5,2,2,2,3,1,1,0,1,1,3,5,2,2,2,2,2,5,2,3,1,1,1,3,4,4,4,2,5,2,2,4,4,4,3,1,1,1,1,1,1,3,2,2,4,1,1,1,1,1,0,0,0,0,1,3,5,2,4,1,0,0,0,0,0,0,0,0,1,3,2,2,4,1,0,0,0,0,0,0,0,0,1,3,5,2,4,1,0,0,0,0,0,0,0,0,1,3,2,2,4,1,0,0,0,0,0,0,0,0,1,3,4,4,4,1,0,0,0,0,0,0,0,0,1,1,1,1,1,1,0,0,0,0},
{0,0,0,0,0,0,1,1,1,0,0,0,0,0,0,0,0,0,0,0,1,3,1,1,0,0,0,0,0,0,0,0,0,0,1,3,3,1,1,0,0,0,0,0,0,0,0,0,1,3,2,3,1,1,0,0,1,1,1,1,1,1,1,3,2,2,3,1,1,0,1,3,3,3,3,3,3,2,2,5,2,3,1,1,1,3,2,2,2,2,5,2,2,2,2,2,3,1,1,3,2,5,2,2,2,2,2,5,2,2,4,1,1,3,4,4,4,4,4,2,2,2,2,4,1,1,1,1,1,1,1,1,1,3,2,5,4,1,1,0,0,0,0,0,0,0,1,3,2,4,1,1,0,0,0,0,0,0,0,0,1,3,4,1,1,0,0,0,0,0,0,0,0,0,1,3,1,1,0,0,0,0,0,0,0,0,0,0,1,1,1,0,0,0,0,0},
};
static const uint16_t arrowCol[4][4] =       // per lane: base, light, dark, speckle
{
{31009,8043,19720,37392},
{1374,62647,49459,49988},
{43222,39423,9091,50604},
{7966,49047,13579,31252},
};

static int laneDown(int lane)              // 1 while held
{
	switch (lane)
	{
		case 0:  return (GPIOB->IDR & (1 << 5)) == 0;   // left
		case 1:  return (GPIOA->IDR & (1 << 11)) == 0;  // down
		case 2:  return (GPIOA->IDR & (1 << 8)) == 0;   // up
		default: return (GPIOB->IDR & (1 << 4)) == 0;   // right
	}
}
static void drawArrow(int x, int y, int lane)
{
	uint16_t buf[196];
	int k;
	for (k = 0; k < 196; k++)
	{
		uint8_t a = arrowArt[lane][k];
		buf[k] = (a == 0) ? 0 : (a == 1) ? OUTLINE : arrowCol[lane][a - 2];   // 0 = black
	}
	putImage(x - 1, y - 1, 14, 14, buf, 0, 0);
}
static void eraseArrow(int x, int oldY, int newY)   // newY < 0: erase all
{
	int h = 14;
	if (newY >= 0 && newY - oldY < 14) h = newY - oldY;
	if (h > 0) fillRectangle(x - 1, oldY - 1, 14, h, 0);
}
// red X over a missed lane
static void drawMissX(int lane)
{
	int k, bx = laneX[lane] - 1, by = HIT_Y - 1;
	for (k = 1; k <= 11; k++)
	{
		fillRectangle(bx + k,      by + k, 2, 2, RGBToWord(255,30,30));
		fillRectangle(bx + 12 - k, by + k, 2, 2, RGBToWord(255,30,30));
	}
}
// raise low notes by octaves
static uint16_t foldFreq(uint16_t f)
{
	while (f && f < MIN_HZ) f *= 2;
	return f;
}
static void drawHUD(uint16_t combo)
{
	printNumber(combo, 68, 10, RGBToWord(255,255,0), 0);
}
// hollow outline at the hit line
static int inArrow(int lane, int r, int c)
{
	if (r < 0 || r > 13 || c < 0 || c > 13) return 0;
	return arrowArt[lane][r * 14 + c] != 0;
}
static int onEdge(int lane, int r, int c)       // arrow pixel next to a clear one
{
	int dr, dc;
	if (!inArrow(lane, r, c)) return 0;
	for (dr = -1; dr <= 1; dr++)
		for (dc = -1; dc <= 1; dc++)
			if (!inArrow(lane, r + dr, c + dc)) return 1;
	return 0;
}
static void drawReceptor(int lane, uint16_t colour)
{
	uint16_t buf[196];
	int r, c;
	for (r = 0; r < 14; r++)
		for (c = 0; c < 14; c++)
		{
			buf[r * 14 + c] = onEdge(lane, r, c) ? colour : 0;
		}
	putImage(laneX[lane] - 1, HIT_Y - 1, 14, 14, buf, 0, 0);
}
// wait for a DOWN press
static void waitForDown(void)
{
	while (laneDown(1)) delay(10);
	while (!laneDown(1)) delay(10);
	while (laneDown(1)) delay(10);
}
// title screen
static void titleScreen(void)
{
	fillRectangle(0, 0, 128, 160, 0);
		printTextX2("PLAYING!", 28, 38, RGBToWord(255,0,255), 0);
	printTextX2("WETHANDS", 16, 58, RGBToWord(0,255,255), 0);
	printText("PRESS DOWN", 29, 80, RGBToWord(255,255,255), 0);
	waitForDown();
}

int main()
{
	uint8_t  status[MAX_NOTES]; // 0 waiting, 1 hit, 2 missed
	int16_t  lastY[MAX_NOTES];  // last drawn y, -1 = not drawn
	const Note *notes;
	unsigned count;
	uint8_t  prev[4];            // last button states
	uint32_t missUntil[4];       // red X end time
	uint8_t  laneDirty[4];       // lane needs repainting
	uint32_t t0, now, soundOffAt;
	uint16_t combo;
	unsigned i;
	int l;
	const uint16_t laneColour[4] = {
		RGBToWord(205,35,35), RGBToWord(40,200,90),
		RGBToWord(70,205,215), RGBToWord(250,200,30) };

	initClock();
	initSysTick();
	setupIO();
	initSound();

	while (1)
	{
		titleScreen();
		notes = song3;
		count = NUM_NOTES;
		if (count > MAX_NOTES) count = MAX_NOTES;

		fillRectangle(0, 0, 128, 160, 0);
		for (i = 0; i < count; i++) { status[i] = 0; lastY[i] = -1; }
		for (l = 0; l < 4; l++) { prev[l] = 0; laneDirty[l] = 0; missUntil[l] = 0; }
		for (l = 0; l < 4; l++) drawReceptor(l, laneColour[l]);
		combo = 0; soundOffAt = 0;
		printText("COMBO", 26, 10, RGBToWord(255,255,255), 0);
		drawHUD(combo);
		t0 = milliseconds;

		while ((milliseconds - t0) < notes[count - 1].t + 1500)
		{
			now = milliseconds - t0;

			// input
			for (l = 0; l < 4; l++)
			{
				int down = laneDown(l);
				if (down && !prev[l])
				{
					for (i = 0; i < count; i++)
					{
						int32_t dt, ad;
						if (status[i] || notes[i].lane != l) continue;
						dt = (int32_t)now - (int32_t)notes[i].t;
						if (dt < -(int32_t)GOOD_MS) break;      // too early
						if (dt >  (int32_t)GOOD_MS) continue;   // too late
						ad = (dt < 0) ? -dt : dt;
						status[i] = 1;
						if (lastY[i] >= 0)
						{
							eraseArrow(laneX[l], lastY[i], -1);
							laneDirty[l] = 1;
						}
						combo++;
						if (ad <= PERFECT_MS)
						{
							printText("PERFECT", TEXT_X, TEXT_Y, RGBToWord(255,255,255), 0);
						}
						else
						{
							printText("GOOD   ", TEXT_X, TEXT_Y, RGBToWord(0,255,0), 0);
						}
						playNote(foldFreq(notes[i].freq));
						soundOffAt = milliseconds + 300;
						drawHUD(combo);
						break;
					}
				}
				prev[l] = down;
			}

			// misses and falling notes
			for (l = 0; l < 4; l++)                      // X timed out
				if (missUntil[l] && now >= missUntil[l]) { missUntil[l] = 0; laneDirty[l] = 1; }
			for (i = 0; i < count; i++)
			{
				int32_t dt;
				int16_t y;
				if (status[i]) continue;
				dt = (int32_t)notes[i].t - (int32_t)now;
				if (dt > TRAVEL_MS) break;                      // not on screen yet
				if (dt < -(int32_t)GOOD_MS)                     // missed
				{
					status[i] = 2;
					if (lastY[i] >= 0)
					{
						eraseArrow(laneX[notes[i].lane], lastY[i], -1);
						laneDirty[notes[i].lane] = 1;
					}
					missUntil[notes[i].lane] = now + MISS_X_MS;
					laneDirty[notes[i].lane] = 1;
					combo = 0;
					printText("MISS   ", TEXT_X, TEXT_Y, RGBToWord(255,0,0), 0);
					drawHUD(combo);
					continue;
				}
				y = (int16_t)(HIT_Y - (dt * (HIT_Y - TOP)) / TRAVEL_MS);
				if (y != lastY[i])
				{
					if (lastY[i] >= 0)
						eraseArrow(laneX[notes[i].lane], lastY[i], y);
					lastY[i] = y;
					laneDirty[notes[i].lane] = 1;
				}
			}
			// repaint changed lanes: outline, arrows, X
			for (l = 0; l < 4; l++)
			{
				if (!laneDirty[l]) continue;
				laneDirty[l] = 0;
				drawReceptor(l, laneColour[l]);
				for (i = 0; i < count; i++)
				{
					if ((int32_t)notes[i].t - (int32_t)now > TRAVEL_MS) break;
					if (status[i] || notes[i].lane != l || lastY[i] < 0) continue;
					drawArrow(laneX[l], lastY[i], l);
				}
				if (missUntil[l]) drawMissX(l);
			}

			// buzzer off
			if (soundOffAt && milliseconds > soundOffAt)
			{
				TIM14->CR1 &= ~1u;
				soundOffAt = 0;
			}
			delay(10);
		}

		TIM14->CR1 &= ~1u;                              // song over: back to the title screen
	}
	return 0;
}

void initSysTick(void)
{
	SysTick->LOAD = 48000;
	SysTick->CTRL = 7;
	SysTick->VAL = 10;
	__asm(" cpsie i "); // enable interrupts
}
void SysTick_Handler(void)
{
	milliseconds++;
}
void initClock(void)
{
// This is potentially a dangerous function as it could
// result in a system with an invalid clock signal - result: a stuck system
        // Set the PLL up
        // First ensure PLL is disabled
        RCC->CR &= ~(1u<<24);
        while( (RCC->CR & (1 <<25))); // wait for PLL ready to be cleared
        
// Warning here: if system clock is greater than 24MHz then wait-state(s) need to be
// inserted into Flash memory interface
				
        FLASH->ACR |= (1 << 0);
        FLASH->ACR &=~((1u << 2) | (1u<<1));
        // Turn on FLASH prefetch buffer
        FLASH->ACR |= (1 << 4);
        // set PLL multiplier to 12 (yielding 48MHz)
        RCC->CFGR &= ~((1u<<21) | (1u<<20) | (1u<<19) | (1u<<18));
        RCC->CFGR |= ((1<<21) | (1<<19) ); 

        // Need to limit ADC clock to below 14MHz so will change ADC prescaler to 4
        RCC->CFGR |= (1<<14);

        // and turn the PLL back on again
        RCC->CR |= (1<<24);        
        // set PLL as system clock source 
        RCC->CFGR |= (1<<1);
}
void delay(volatile uint32_t dly)
{
	uint32_t end_time = dly + milliseconds;
	while(milliseconds != end_time)
		__asm(" wfi "); // sleep
}

void enablePullUp(GPIO_TypeDef *Port, uint32_t BitNumber)
{
	Port->PUPDR = Port->PUPDR &~(3u << BitNumber*2); // clear pull-up resistor bits
	Port->PUPDR = Port->PUPDR | (1u << BitNumber*2); // set pull-up bit
}
void pinMode(GPIO_TypeDef *Port, uint32_t BitNumber, uint32_t Mode)
{
	/*
	*/
	uint32_t mode_value = Port->MODER;
	Mode = Mode << (2 * BitNumber);
	mode_value = mode_value & ~(3u << (BitNumber * 2));
	mode_value = mode_value | Mode;
	Port->MODER = mode_value;
}
int isInside(uint16_t x1, uint16_t y1, uint16_t w, uint16_t h, uint16_t px, uint16_t py)
{
	// checks to see if point px,py is within the rectange defined by x,y,w,h
	uint16_t x2,y2;
	x2 = x1+w;
	y2 = y1+h;
	int rvalue = 0;
	if ( (px >= x1) && (px <= x2))
	{
		// ok, x constraint met
		if ( (py >= y1) && (py <= y2))
			rvalue = 1;
	}
	return rvalue;
}

void setupIO()
{
	RCC->AHBENR |= (1 << 18) + (1 << 17); // enable Ports A and B
	display_begin();
	pinMode(GPIOB,4,0);
	pinMode(GPIOB,5,0);
	pinMode(GPIOA,8,0);
	pinMode(GPIOA,11,0);
	enablePullUp(GPIOB,4);
	enablePullUp(GPIOB,5);
	enablePullUp(GPIOA,11);
	enablePullUp(GPIOA,8);
}