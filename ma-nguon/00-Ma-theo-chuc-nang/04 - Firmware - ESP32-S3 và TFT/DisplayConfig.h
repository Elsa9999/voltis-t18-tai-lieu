// Firmware · ESP32-S3 và TFT   /   Bản 19/12   /   DisplayConfig.h
// Khai báo cấu hình màn hình. Cần đối chiếu chân thực tế của bo trước khi thay, vì phần mềm không tự phát hiện cách đấu dây.
// Mã này được biên dịch cho bo. Kiểm tra thời gian, bộ nhớ và đường gọi từ chương trình chính trước khi kết luận một nhánh đang hoạt động.
#pragma once
// Set these only after checking the received module and free GPIOs on the soldered board.
// No guessed wiring is driven by the supplied binary.
#ifndef HMI_HW_READY
#define HMI_HW_READY 1
#endif
#ifndef HMI_PANEL_ILI9341
#define HMI_PANEL_ILI9341 0
#endif
#ifndef HMI_TOUCH_XPT2046
#define HMI_TOUCH_XPT2046 1
#endif
constexpr int HMI_SCLK=40, HMI_MOSI=41, HMI_MISO=42;
constexpr int HMI_CS=38, HMI_DC=39, HMI_RST=14, HMI_BL=21;
constexpr int HMI_TOUCH_CS=9, HMI_TOUCH_IRQ=11;
constexpr bool HMI_INVERT=false, HMI_RGB_ORDER=false;
constexpr int HMI_ROTATION=1;
constexpr int HMI_TOUCH_X_MIN=200,HMI_TOUCH_X_MAX=3900,HMI_TOUCH_Y_MIN=200,HMI_TOUCH_Y_MAX=3900;
constexpr bool reservedPin(int p){return p==4||p==5||p==6||p==7||p==10||p==12||p==13||p==19||p==20||p==0||p==3||p==45||p==46||(p>=22&&p<=37);}
constexpr int hmiPins[]={HMI_SCLK,HMI_MOSI,HMI_MISO,HMI_CS,HMI_DC,HMI_RST,HMI_BL,HMI_TOUCH_CS,HMI_TOUCH_IRQ};
constexpr bool uniquePin(int i,int j){return j>=i?true:(hmiPins[i]<0||hmiPins[i]!=hmiPins[j])&&uniquePin(i,j+1);}
constexpr bool allPins(int i){return i>=9?true:(hmiPins[i]<0||hmiPins[i]<=48&&!reservedPin(hmiPins[i]))&&uniquePin(i,0)&&allPins(i+1);}
constexpr bool validPins(){return HMI_SCLK>=0&&HMI_MOSI>=0&&HMI_CS>=0&&HMI_DC>=0&&(!HMI_TOUCH_XPT2046||(HMI_MISO>=0&&HMI_TOUCH_CS>=0))&&allPins(0);}
#if HMI_HW_READY
static_assert(validPins(),"Review HMI pins: ADC / USB / flash / PSRAM and boot pins must not conflict");
#endif
