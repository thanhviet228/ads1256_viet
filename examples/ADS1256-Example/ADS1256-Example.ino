//Đoạn code này thuộc về thư viện ADS1256 được phát triển bởi Curious Scientist
//Tài liệu chi tiết có thể xem tại: https://curiousscientist.tech/ads1256-custom-library

// ================== GIẢI THÍCH CHUNG (dành cho người không rành lập trình) ==================
// Đây là file ví dụ (demo) cho thư viện ADS1256. ADS1256 là một con chip chuyên
// dùng để đo điện áp (analog) một cách rất chính xác, và nó nối với Arduino/vi
// điều khiển qua chuẩn giao tiếp SPI.
//
// Cách hoạt động tổng quát của file này:
// 1) Trong hàm setup() (chạy 1 lần lúc khởi động): khởi tạo chip ADS1256, đặt một vài
//    cấu hình mặc định (độ khuếch đại, kênh đo, tốc độ lấy mẫu).
// 2) Trong hàm loop() (chạy liên tục, lặp đi lặp lại): cho người dùng gõ 1 ký tự
//    lệnh qua "Serial Monitor" (cửa sổ giao tiếp máy tính <-> Arduino), rồi thực
//    hiện hành động tương ứng (đo 1 lần, đo liên tục, đổi kênh, đổi tốc độ...).
//
// Bạn không cần hiểu sâu về SPI hay thanh ghi để dùng file này - chỉ cần mở
// Serial Monitor, đặt tốc độ 115200 baud, và gõ các ký tự lệnh được liệt kê
// trong từng "case" bên dưới (vd: gõ 'T' để kiểm tra kết nối, gõ 'a' để đo 1 lần,
// gõ 'I' để kiểm tra + in giải thích trạng thái TẤT CẢ các thanh ghi hiện tại).
// ===============================================================================================
//test
#include <ADS1256.h>

//#define ADS1256_SPI_ALREADY_STARTED  
//Ngăn chặn việc gọi _spi->begin() bên trong để cho phép khởi tạo SPI tùy chỉnh.

//Các định nghĩa chân cắm dành riêng cho nền tảng
//Đoạn dưới đây tự động nhận diện loại vi điều khiển (RP2040, STM32, Teensy, ESP32...)
//và gán sẵn các chân SPI phù hợp cho từng loại. Bạn không cần sửa đoạn này,
//trừ khi bạn muốn đổi sang dùng 1 bus SPI khác (vd SPI1, SPI2, HSPI...).
#if defined(ARDUINO_ARCH_RP2040)
#pragma message "Using RP2040"
//#define USE_SPI1 //Tùy chọn USE_SPI cho RP2040 - Bỏ chú thích để sử dụng SPI1
#if defined(USE_SPI1)
#pragma message "Using SPI1 (SPI1)"
#define SPI_MOSI 11
#define SPI_MISO 12
#define SPI_SCK 10
#define USE_SPI SPI1
#else
#pragma message "Using SPI (SPI0)"
#define SPI_MOSI 3  //19
#define SPI_MISO 4  //16
#define SPI_SCK 2   //18
#define USE_SPI SPI
#endif
//-----------------------------------------

#elif defined(ARDUINO_ARCH_STM32)
#pragma message "Using STM32"
//#define USE_SPI2  //Uncomment to use SPI2
#if defined(USE_SPI2)
#pragma message "Using SPI2"
#define USE_SPI spi2
SPIClass spi2(PB15, PB14, PB13);  //MOSI, MISO, SCK
#else
#pragma message "Using SPI (SPI1)"
#define USE_SPI SPI  //SPI1 mặc định, được khởi tạo sẵn dưới tên 'SPI' trên các chân PA7, PA6, PA5.
#endif
                                  //-----------------------------------------
#elif defined(TEENSYDUINO)
#pragma message "Using Teensy"
//#define USE_SPI1 //Bỏ chú thích để sử dụng SPI1 trên Teensy 4.0 hoặc 4.1
//#define USE_SPI2 //Bỏ chú thích để sử dụng SPI2 trên Teensy 4.0 hoặc 4.1
#if defined(USE_SPI2)
#pragma message "Using SPI2 (SPI3)"
#define USE_SPI SPI2
#elif defined(USE_SPI1)
#pragma message "Using SPI1 (SPI2)"
#define USE_SPI SPI1
#else
#pragma message "Using SPI (SPI1)"
#define USE_SPI SPI
#endif
//-----------------------------------------

#elif defined(ARDUINO_ARCH_ESP32)
#pragma message "Using ESP32"
SPIClass hspi(HSPI);
//#define USE_HSPI  // Bỏ chú thích để sử dụng HSPI thay vì VSPI.
#if defined(USE_HSPI)
#pragma message "Using HSPI"
#define USE_SPI hspi
#else
#pragma message "Using VSPI"
#define USE_SPI SPI
#endif
//-----------------------------------------
#else  //Mặc định dự phòng (Arduino AVR)
#define SPI_MOSI MOSI
#define SPI_MISO MISO
#define SPI_SCK SCK
#define USE_SPI SPI
//-----------------------------------------
#endif


//Dưới đây là một vài ví dụ về mô tả chân cho các vi điều khiển khác nhau mà tôi đã sử dụng:
//Thứ tự tham số là: DRDY, RESET, SYNC(PDWN), CS, VREF (điện áp tham chiếu, dạng số thực).
//ADS1256 A(2, ADS1256::PIN_UNUSED, 8, 10, 2.500, &USE_SPI);          //Arduino Nano/Uno - OK
//ADS1256 A(7, ADS1256::PIN_UNUSED, 10, 9, 2.500, &USE_SPI);          //ATmega32U4 -OK
//ADS1256 A(16, 17, ADS1256::PIN_UNUSED, 15, 2.500, &USE_SPI);        //ESP32 WROOM 32 - OK (HSPI+VSPI)
//ADS1256 A(7, ADS1256::PIN_UNUSED, 8, 10, 2.500, &USE_SPI);          //Teensy 4.0 - OK
//ADS1256 A(7, ADS1256::PIN_UNUSED, 6, 5, 2.500, &USE_SPI);           //RP2040 Waveshare Mini - OK - dòng này liên tục gây lỗi, cần xem lại
//Điện áp tham chiếu thực tế đo được trên mạch (V). Phải khai báo đúng thì kết quả Volt mới chính xác.
const float VREF = 2.499523;
//Raspberry Pi Pico (RP2040): DRDY=GP18, RESET=GP20, SYNC/PDWN=GP21, CS=GP19; SPI0: SCK=GP2, MOSI=GP3, MISO=GP4
ADS1256 A(18, 20, 21, 19, VREF, &USE_SPI);
//ADS1256 A(15, ADS1256::PIN_UNUSED, 14, 17, 2.500, &USE_SPI);        // SPI bus.  RP2040 Pico W - OK
//ADS1256 A(PA2, ADS1256::PIN_UNUSED, ADS1256::PIN_UNUSED, PA4, 2.500, &USE_SPI); ///STM32 "blue pill" - SPI1 - OK
//ADS1256 A(PB10, PB11, ADS1256::PIN_UNUSED, PB12, 2.500, &USE_SPI);  //STM32 "blue pill" - SPI2 - OK

long rawConversion = 0;  //24-bit raw value - Kết quả đo "thô" (dạng số nguyên)
float voltageValue = 0;  //Kết quả đo đã đổi ra Volt, dễ đọc

int singleEndedChannels[8] = { SING_0, SING_1, SING_2, SING_3, SING_4, SING_5, SING_6, SING_7 };  //Mảng lưu trữ các kênh đơn đầu - single-ended 
int differentialChannels[4] = { DIFF_0_1, DIFF_2_3, DIFF_4_5, DIFF_6_7 };                         //Mảng lưu trữ các kênh vi sai - differential 
int inputChannel = 0;                                                                             //Số được sử dụng để chọn kênh từ hai mảng nêu trên.
char inputMode = ' ';                                                             //có thể là 's' và 'd': đơn đầu (single-ended) và vi sai (differential)

int pgaValues[7] = { PGA_1, PGA_2, PGA_4, PGA_8, PGA_16, PGA_32, PGA_64 };  //Mảng lưu trữ các thiết lập PGA
int pgaSelection = 0;               //Giá trị số được sử dụng để chọn giá trị PGA từ mảng nêu trên.

int drateValues[16] = {
  DRATE_30000SPS,
  DRATE_15000SPS,
  DRATE_7500SPS,
  DRATE_3750SPS,
  DRATE_2000SPS,
  DRATE_1000SPS,
  DRATE_500SPS,
  DRATE_100SPS,
  DRATE_60SPS,
  DRATE_50SPS,
  DRATE_30SPS,
  DRATE_25SPS,
  DRATE_15SPS,
  DRATE_10SPS,
  DRATE_5SPS,
  DRATE_2SPS
};  //Mảng lưu trữ các tốc độ lấy mẫu

int drateSelection = 0;  //Số được sử dụng để chọn tốc độ lấy mẫu từ mảng nêu trên.

//Tên hiển thị (dạng chữ, dễ đọc) tương ứng 1-1 với từng giá trị trong mảng drateValues[] ở trên.
//Dùng để "tra ngược": từ 1 giá trị byte đọc được trong thanh ghi DRATE, 
//tìm ra tên tốc độ để in cho dễ hiểu.
const char* drateNames[16] = {
  "30000 SPS", "15000 SPS", "7500 SPS", "3750 SPS", "2000 SPS", "1000 SPS",
  "500 SPS", "100 SPS", "60 SPS", "50 SPS", "30 SPS", "25 SPS",
  "15 SPS", "10 SPS", "5 SPS", "2,5 SPS"
};

String registers[11] = {
  "STATUS",
  "MUX",
  "ADCON",
  "DRATE",
  "IO",
  "OFC0",
  "OFC1",
  "OFC2",
  "FSC0",
  "FSC1",
  "FSC2"
};  //Mảng để lưu trữ các thanh ghi
int registerToRead = 0;        //Số hiệu thanh ghi cần đọc
int registerToWrite = 0;       //Số hiệu thanh ghi cần ghi
int registerValueToWrite = 0;  //Giá trị cần ghi vào thanh ghi đã chọn

//SỬA LỖI (#2): hàm trợ giúp này thay cho kiểu "while (!Serial.available());" cũ.
//Trước đây, nếu người dùng gõ 1 lệnh (vd: 'M') nhưng không gõ tiếp phần còn lại,
//chương trình sẽ bị "treo" vĩnh viễn tại đó vì chờ dữ liệu mãi không đến.
//Hàm này chỉ cho tối đa "timeoutMs" mili-giây; nếu hết thời gian vẫn không có
//dữ liệu mới, nó in ra thông báo lỗi và trả về false để lệnh hiện tại bị hủy bỏ,
//chương trình quay lại vòng loop() bình thường thay vì bị treo.
bool waitForSerialInput(unsigned long timeoutMs = 3000) {
  unsigned long startTime = millis();
  while (!Serial.available()) {
    if (millis() - startTime > timeoutMs) {
      Serial.println("Lỗi: Hết thời gian chờ dữ liệu từ Serial. Lệnh bị hủy.");
      return false;
    }
  }
  return true;
}

//In 1 byte dưới dạng nhị phân, luôn đủ 8 chữ số (có số 0 đứng trước nếu cần)
//Ví dụ: giá trị 3 (0b00000011) sẽ được in ra là "00000011" thay vì chỉ "11"
void printBinary8(byte value) {
  for (int8_t b = 7; b >= 0; b--) {
    Serial.print(bitRead(value, b));
  }
}

//Đổi 1 giá trị "nibble" (4 bit, 0-15) trong thanh ghi MUX thành tên kênh để người dùng dễ đọc
//Theo datasheet: 0-7 là AIN0-AIN7, 1xxx (8-15) là AINCOM (chân mass nội bộ dùng cho chế độ đơn)
String muxChannelName(uint8_t nibble) {
  //SỬA LỖI: datasheet quy định chỉ cần bit 3 = 1 (1xxx) là AINCOM; thư viện dùng 0xF (SING_x) nên
  //điều kiện cũ "== 8" làm lệnh 'I' báo sai chế độ đơn thành vi sai.
  if (nibble & 0x08) {
    return "AINCOM";
  } else {
    return "AIN" + String(nibble & 0x07);
  }
}

//====================================================================================================
//HÀM KIỂM TRA TRẠNG THÁI CÁC THANH GHI: đọc toàn bộ 11 thanh ghi của ADS1256, in lên Serial Monitor
//và giải thích ý nghĩa từng phần (giống như "dashboard" trạng thái của chip).
//Gọi hàm này bằng cách gõ ký tự 'I' (Inspect) trong Serial Monitor.
//Mục đích: giúp người dùng nhanh chóng biết chip đang được cấu hình như thế nào (kênh đang đo,
//hệ số khuếch đại, tốc độ lấy mẫu, các giá trị hiệu chuẩn...) mà không cần tra tay từng thanh ghi.
//====================================================================================================
void printAllRegistersStatus() {
  Serial.println();
  Serial.println(F("================ TRẠNG THÁI CÁC THANH GHI ADS1256 ================"));

  //Đọc tất cả 11 thanh ghi (địa chỉ 0 đến 10) về trước, lưu vào mảng để xử lý bên dưới
  byte regValues[11];
  for (int i = 0; i <= 10; i++) {
    regValues[i] = (byte)A.readRegister(i);
    delay(20);
  }

  //Bảng tổng quan: tên thanh ghi - thập phân - hex - nhị phân
  Serial.println(F("Địa chỉ | Tên     | DEC | HEX  | Nhị phân"));
  for (int i = 0; i <= 10; i++) {
    Serial.print(F("  "));
    Serial.print(i);
    Serial.print(F("     | "));
    Serial.print(registers[i]);
    for (unsigned int p = registers[i].length(); p < 8; p++) {
      Serial.print(' ');  //căn lề cho các tên thanh ghi ngắn hơn
    }
    Serial.print(F("| "));
    Serial.print(regValues[i]);
    Serial.print(F(" | 0x"));
    if (regValues[i] < 0x10) Serial.print('0');
    Serial.print(regValues[i], HEX);
    Serial.print(F(" | "));
    printBinary8(regValues[i]);
    Serial.println();
  }

  //---------------- STATUS (0x00) ----------------
  Serial.println();
  Serial.println(F("--- STATUS (thanh ghi trạng thái chung) ---"));
  byte statusValue = regValues[0];
  Serial.print(F("  ID chip (bit 7-4, chỉ đọc): "));
  Serial.println((statusValue >> 4) & 0x0F);
  Serial.print(F("  Thứ tự bit ORDER (bit 3): "));
  Serial.println(bitRead(statusValue, 3) == 0 ? F("MSB trước (mặc định)") : F("LSB trước"));
  Serial.print(F("  Tự động hiệu chuẩn ACAL (bit 2): "));
  Serial.println(bitRead(statusValue, 2) == 1 ? F("ĐANG BẬT") : F("ĐANG TẮT"));
  Serial.print(F("  Bộ đệm đầu vào BUFEN (bit 1): "));
  Serial.println(bitRead(statusValue, 1) == 1 ? F("ĐANG BẬT (khuyến nghị)") : F("ĐANG TẮT"));
  Serial.print(F("  DRDY (bit 0, chỉ đọc): "));
  Serial.println(bitRead(statusValue, 0) == 0 ? F("Sẵn sàng dữ liệu mới") : F("Chưa sẵn sàng / đang chuyển đổi"));

  //---------------- MUX (0x01) ----------------
  Serial.println();
  Serial.println(F("--- MUX (kênh đầu vào đang chọn) ---"));
  byte muxValue = regValues[1];
  uint8_t pSel = (muxValue >> 4) & 0x0F;
  uint8_t nSel = muxValue & 0x0F;
  Serial.print(F("  Kênh dương PSEL (bit 7-4): "));
  Serial.println(muxChannelName(pSel));
  Serial.print(F("  Kênh âm  NSEL (bit 3-0): "));
  Serial.println(muxChannelName(nSel));
  if (nSel & 0x08) {
    Serial.print(F("  => Đang đo CHẾ ĐỘ ĐƠN (single-ended): "));
    Serial.print(muxChannelName(pSel));
    Serial.println(F(" so với AINCOM (mass)"));
  } else {
    Serial.print(F("  => Đang đo CHẾ ĐỘ VI SAI (differential): "));
    Serial.print(muxChannelName(pSel));
    Serial.print(F(" - "));
    Serial.println(muxChannelName(nSel));
  }

  //---------------- ADCON (0x02) ----------------
  Serial.println();
  Serial.println(F("--- ADCON (khuếch đại & clock) ---"));
  byte adconValue = regValues[2];
  uint8_t clkBits = (adconValue >> 5) & 0x03;
  uint8_t sdcsBits = (adconValue >> 3) & 0x03;
  uint8_t pgaBits = adconValue & 0x07;
  Serial.print(F("  CLKOUT (bit 6-5): "));
  Serial.println(clkBits);
  Serial.print(F("  SDCS - Sensor Detect Current (bit 4-3): "));
  Serial.println(sdcsBits == 0 ? F("TẮT (mặc định)") : F("ĐANG BẬT"));
  Serial.print(F("  PGA - Hệ số khuếch đại (bit 2-0): x"));
  uint8_t pgaCode = (pgaBits > 6) ? 6 : pgaBits;  //SỬA LỖI: mã 7 cũng là x64 (không phải x128)
  Serial.println((int)pow(2, pgaCode));
  Serial.print(F("  => Dải điện áp vi sai tối đa +/- "));
  Serial.print(2.0 * VREF / pow(2, pgaCode), 4);
  Serial.println(F(" V (= 2*VREF/PGA)"));

  //---------------- DRATE (0x03) ----------------
  Serial.println();
  Serial.println(F("--- DRATE (tốc độ lấy mẫu) ---"));
  byte drateValue = regValues[3];
  bool drateFound = false;
  for (int i = 0; i < 16; i++) {
    if (drateValues[i] == drateValue) {
      Serial.print(F("  => Tốc độ lấy mẫu hiện tại: "));
      Serial.println(drateNames[i]);
      drateFound = true;
      break;
    }
  }
  if (!drateFound) {
    Serial.println(F("  => Giá trị không khớp với bảng tốc độ chuẩn (có thể là giá trị tùy chỉnh)"));
  }

  //---------------- IO (0x04) ----------------
  Serial.println();
  Serial.println(F("--- IO (4 chân GPIO phụ D0-D3) ---"));
  byte ioValue = regValues[4];
  for (int pinNumber = 3; pinNumber >= 0; pinNumber--) {
    Serial.print(F("  D"));
    Serial.print(pinNumber);
    Serial.print(F(": chiều = "));
    Serial.print(bitRead(ioValue, pinNumber + 4) == 1 ? F("INPUT ") : F("OUTPUT"));
    Serial.print(F(", giá trị hiện tại = "));
    Serial.println(bitRead(ioValue, pinNumber));
  }

  //---------------- OFC0/OFC1/OFC2 (0x05-0x07) - Hiệu chuẩn Offset ----------------
  Serial.println();
  Serial.println(F("--- OFC0/OFC1/OFC2 (hệ số hiệu chuẩn OFFSET, 24-bit, có dấu) ---"));
  long ofcRaw = ((long)regValues[7] << 16) | ((long)regValues[6] << 8) | regValues[5];
  if (ofcRaw & 0x800000) {  //Nếu bit dấu (bit 23) là 1 -> đây là số âm dạng bù 2
    ofcRaw -= 0x1000000;
  }
  Serial.print(F("  Giá trị Offset Calibration (thập phân, có dấu): "));
  Serial.println(ofcRaw);

  //---------------- FSC0/FSC1/FSC2 (0x08-0x0A) - Hiệu chuẩn Full-Scale ----------------
  Serial.println();
  Serial.println(F("--- FSC0/FSC1/FSC2 (hệ số hiệu chuẩn FULL-SCALE, 24-bit, không dấu) ---"));
  unsigned long fscRaw = ((unsigned long)regValues[10] << 16) | ((unsigned long)regValues[9] << 8) | regValues[8];
  Serial.print(F("  Giá trị Full-Scale Calibration (thập phân): "));
  Serial.println(fscRaw);
  Serial.println(F("  (Giá trị này do chip tự tính khi chạy SELFCAL/SYSGCAL, không cần chỉnh tay)"));

  Serial.println(F("====================================================================="));
  Serial.println();
}

//====================================================================================================
//PHẦN MỚI: QUẢN LÝ TỐC ĐỘ THEO CHẾ ĐỘ ĐO, KIỂM TRA LẠI THANH GHI SAU KHI CẤU HÌNH, BẢNG HƯỚNG DẪN
//====================================================================================================

//Tốc độ lấy mẫu danh nghĩa (SPS) ứng với từng phần tử của drateValues[]
const float drateNominal[16] = { 30000, 15000, 7500, 3750, 2000, 1000, 500, 100, 60, 50, 30, 25, 15, 10, 5, 2.5 };

//Số mẫu của lệnh 'K' (đo nhanh vào RAM). Pico có 264 KB RAM nên 30000 mẫu x 4 byte = 120 KB là an toàn.
#if defined(ARDUINO_ARCH_RP2040)
#define BURST_SAMPLES 30000
#else
#define BURST_SAMPLES 1000
#endif
int32_t burstBuf[BURST_SAMPLES];

//Các chế độ đo và dải chỉ số tốc độ (index trong drateValues[]) cho phép ở mỗi chế độ
//Chú ý: Arduino tự sinh prototype hàm lên đầu file, nên các hàm bên dưới nhận tham số chế độ kiểu int (không dùng kiểu enum tự định nghĩa).
enum MeasMode { MODE_SINGLE = 0, MODE_STREAM, MODE_SCAN, MODE_BURST, MODE_NOSYNC };
struct ModeRule {
  const char* name;
  int minIdx;
  int maxIdx;
};
const ModeRule modeRules[5] = {
  { "Đo 1 lần (a)", 0, 15 },                          //mọi tốc độ
  { "Đo liên tục 1 kênh, in từng mẫu (G)", 5, 15 },   //<= 1000 SPS: in float qua USB từng mẫu không theo kịp tốc độ cao
  { "Quét nhiều kênh, in từng vòng (C, D)", 5, 15 },  //<= 1000 SPS: như trên, và mỗi lần đổi kênh phải chờ bộ lọc ổn định
  { "Đo nhanh vào RAM (B, K, Q, E)", 0, 5 },          //>= 1000 SPS: để thời gian đo không quá ~40 s và đạt tốc độ cao
  { "Quét không SYNC, thử nghiệm (X, Y)", 0, 0 }      //chỉ 30000 SPS: các tốc độ thấp hơn không nhanh hơn cách có SYNC (xem Table 14/15)
};

//Danh sách mã MUX để quét bằng lệnh Q/E/X/Y
const uint8_t muxSingleList[8] = { SING_0, SING_1, SING_2, SING_3, SING_4, SING_5, SING_6, SING_7 };
const uint8_t muxDiffList[4] = { DIFF_0_1, DIFF_2_3, DIFF_4_5, DIFF_6_7 };
//Tốc độ quét MUX cộng dồn theo datasheet (Table 14, fCLKIN = 7,68 MHz)
const float cyclingDatasheet[16] = { 4374, 3817, 3043, 2165, 1438, 837, 456, 98, 59, 50, 30, 25, 15, 10, 5, 2.5 };
//Số chu kỳ DRDY cần bỏ sau khi đổi MUX nếu không dùng SYNC (Table 15)
const uint8_t drateDiscard[16] = { 5, 3, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };

//Thanh ghi mong đợi (theo phần mềm) và mặt nạ bit được so sánh
//STATUS: chỉ so bit 3-1 (bit 7-4 là ID, bit 0 là DRDY, bit 2 ACAL vẫn so)
//ADCON: bit 7 dự trữ. IO: chỉ so 4 bit hướng (bit 7-4), 4 bit thấp phụ thuộc mức chân.
const byte regMask[11] = { 0x0E, 0xFF, 0x7F, 0xFF, 0xF0, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
byte expectedReg[11];
byte currentDrate = DRATE_30000SPS;  //giá trị DRATE thực tế đọc lại từ chip lần kiểm tra gần nhất

int drateIndexFromValue(byte v) {
  for (int i = 0; i < 16; i++) {
    if (drateValues[i] == v) return i;
  }
  return -1;
}

//In danh sách các tốc độ được phép của 1 chế độ
void printAllowedRates(int m) {
  for (int i = modeRules[m].minIdx; i <= modeRules[m].maxIdx; i++) {
    Serial.print(F("    F"));
    Serial.print(i);
    Serial.print(F(" = "));
    Serial.println(drateNames[i]);
  }
}

//Kiểm tra tốc độ hiện tại có hợp lệ cho chế độ đo m hay không. Nếu không: báo lỗi, KHÔNG đo.
bool checkDrateForMode(int m) {
  int idx = drateIndexFromValue(currentDrate);
  if (idx >= modeRules[m].minIdx && idx <= modeRules[m].maxIdx) return true;
  Serial.print(F("Lỗi: chế độ \""));
  Serial.print(modeRules[m].name);
  Serial.print(F("\" không dùng được với tốc độ hiện tại ("));
  Serial.print(idx >= 0 ? drateNames[idx] : "không rõ");
  Serial.println(F(")."));
  Serial.println(F("  Hãy đặt lại tốc độ bằng lệnh F<k> với một trong các giá trị sau:"));
  printAllowedRates(m);
  return false;
}

//Đọc lại 11 thanh ghi, so với giá trị mong đợi, in bảng kết quả.
//writtenReg: số thanh ghi vừa được người dùng ghi (để so cả OFC/FSC), -1 nếu không có.
//Trả về true nếu mọi thanh ghi cần so đều khớp.
bool verifyRegisters(int writtenReg) {
  byte actual[11];
  for (int i = 0; i <= 10; i++) {
    actual[i] = (byte)A.readRegister(i);
  }
  bool allOk = true;
  Serial.println(F("--- Đọc lại thanh ghi ADS1256 để kiểm tra ---"));
  Serial.println(F("Thanh ghi | Mong đợi | Đọc được | Kết quả"));
  for (int i = 0; i <= 10; i++) {
    bool compare = (i <= 4) || (i == writtenReg);  //OFC/FSC tự thay đổi sau hiệu chuẩn nên chỉ so khi người dùng vừa ghi
    bool ok = (((actual[i] ^ expectedReg[i]) & regMask[i]) == 0);
    Serial.print(registers[i]);
    for (unsigned int p = registers[i].length(); p < 9; p++) Serial.print(' ');
    Serial.print(F("| 0x"));
    if (expectedReg[i] < 0x10) Serial.print('0');
    Serial.print(expectedReg[i], HEX);
    Serial.print(F("     | 0x"));
    if (actual[i] < 0x10) Serial.print('0');
    Serial.print(actual[i], HEX);
    Serial.print(F("     | "));
    if (!compare) {
      Serial.println(F("(thông tin, tự cập nhật sau hiệu chuẩn)"));
      expectedReg[i] = actual[i];
    } else if (ok) {
      Serial.println(F("OK"));
    } else {
      Serial.println(F("SAI!"));
      allOk = false;
    }
  }
  currentDrate = actual[3];
  if (allOk) {
    Serial.println(F(">>> ADS1256 đang ở đúng trạng thái đã cài đặt."));
  } else {
    Serial.println(F(">>> CẢNH BÁO: có thanh ghi KHÔNG khớp giá trị mong đợi! Kiểm tra dây SPI/nguồn/clock hoặc gửi lại lệnh."));
  }
  Serial.println();
  return allOk;
}

//In tốc độ mà từng chế độ đo chấp nhận cho 1 chỉ số tốc độ
void printRateUsage(int idx) {
  Serial.print(F("  Tốc độ "));
  Serial.print(drateNames[idx]);
  Serial.print(F(" dùng được cho: "));
  bool any = false;
  for (int m = 0; m < 5; m++) {
    if (idx >= modeRules[m].minIdx && idx <= modeRules[m].maxIdx) {
      Serial.print(any ? F("; ") : F(""));
      Serial.print(modeRules[m].name);
      any = true;
    }
  }
  Serial.println();
}

void printHelp() {
  Serial.println();
  Serial.println(F("================ DANH SÁCH LỆNH (gõ lệnh rồi Enter) ================"));
  Serial.println(F(" ?  hoặc h : in lại bảng này"));
  Serial.println(F(" T         : kiểm tra kết nối serial"));
  Serial.println(F(" I         : đọc và giải thích TẤT CẢ thanh ghi"));
  Serial.println(F("--- CẤU HÌNH (sau mỗi lệnh chương trình tự đọc lại thanh ghi để kiểm tra) ---"));
  Serial.println(F(" Ms<k>     : chọn kênh đơn AINk-AINCOM, k = 0..7        (vd: Ms3)"));
  Serial.println(F(" Md<k>     : chọn kênh vi sai, k = 0..3 (0=AIN0-1, 1=AIN2-3, 2=AIN4-5, 3=AIN6-7)"));
  Serial.println(F(" P<k>      : PGA, k = 0..6 -> x1, x2, x4, x8, x16, x32, x64 (vd: P0)"));
  Serial.println(F(" F<k>      : tốc độ lấy mẫu, k = 0..15 (vd: F0 = 30000 SPS), xem bảng dưới"));
  Serial.println(F(" R<n>      : đọc thanh ghi n = 0..10 (0=STATUS 1=MUX 2=ADCON 3=DRATE 4=IO 5-7=OFC 8-10=FSC)"));
  Serial.println(F(" W<n> <v>  : ghi giá trị v (0..255, thập phân) vào thanh ghi n, vd: W1 35"));
  Serial.println(F(" L         : tự hiệu chuẩn (SELFCAL)"));
  Serial.println(F("--- ĐO (không kiểm tra thanh ghi; chỉ kiểm tra tốc độ hiện tại có phù hợp chế độ đo) ---"));
  Serial.println(F(" a         : đo 1 lần trên kênh đã chọn                     [mọi tốc độ]"));
  Serial.println(F(" G         : đo liên tục 1 kênh, in từng mẫu; gõ 's' để dừng [F5..F15, tức <= 1000 SPS]"));
  Serial.println(F(" C         : quét 8 kênh đơn AIN0..7, in mỗi vòng 1 dòng; 's' dừng [F5..F15]"));
  Serial.println(F(" D         : quét 4 kênh vi sai, in mỗi vòng 1 dòng; 's' dừng   [F5..F15]"));
  Serial.println(F(" B         : thử tốc độ: đọc 30000 mẫu, không in, báo SPS thực [F0..F5, tức >= 1000 SPS]"));
  Serial.println(F(" Q         : quét 8 kênh đơn vào RAM (có SYNC, chuẩn datasheet), in thống kê + dữ liệu [F0..F5]"));
  Serial.println(F(" E         : quét 4 kênh vi sai vào RAM (có SYNC)                       [F0..F5]"));
  Serial.println(F(" X / Y     : như Q / E nhưng KHÔNG SYNC/WAKEUP (thử nghiệm, chỉ F0 = 30000 SPS)."));
  Serial.println(F("             Kiểm tra rò kênh: so trung bình từng kênh giữa Q và X khi các kênh có điện áp khác nhau."));
  Serial.print(F(" K         : đo nhanh "));
  Serial.print(BURST_SAMPLES);
  Serial.println(F(" mẫu vào RAM rồi in ra (cách đo 30 kSPS) [F0..F5]"));
  Serial.println(F(" s         : dừng đo liên tục"));
  Serial.println(F("--- BẢNG TỐC ĐỘ (lệnh F<k>) ---"));
  for (int i = 0; i < 16; i++) {
    Serial.print(F(" F"));
    Serial.print(i);
    Serial.print(F(" = "));
    Serial.println(drateNames[i]);
  }
  Serial.println(F("Lưu ý: 30 kSPS chỉ đạt khi đo 1 kênh (lệnh B hoặc K); quét nhiều kênh tối đa ~4374 mẫu/s cộng dồn (lệnh Q/E). Điện áp đầu vào mỗi chân phải nằm trong 0..3 V khi BUFEN bật."));
  Serial.println(F("====================================================================="));
  Serial.println();
}

//Quét nhiều kênh vào RAM bằng thư viện (tốc độ cao nhất), rồi in thống kê và dữ liệu.
//useSync = true: cách chuẩn của datasheet. false: thử nghiệm không SYNC/WAKEUP.
void runBufferedScan(const uint8_t* list, uint8_t n, bool useSync, int mode) {
  if (!checkDrateForMode(mode)) return;
  int idx = drateIndexFromValue(currentDrate);
  uint32_t scans = BURST_SAMPLES / n;

  unsigned long t0 = micros();
  bool ok = A.scanToBuffer(list, n, scans, burstBuf, useSync, drateDiscard[idx]);
  unsigned long dt = micros() - t0;
  expectedReg[1] = list[0];  //MUX kết thúc ở kênh đầu tiên của danh sách
  if (!ok) {
    Serial.println(F("Lỗi: DRDY không xuống thấp - bỏ kết quả."));
    return;
  }

  double total = (double)scans * n * 1000000.0 / dt;
  Serial.print(useSync ? F("Quét CÓ SYNC/WAKEUP: ") : F("Quét KHÔNG SYNC (thử nghiệm): "));
  Serial.print(n);
  Serial.print(F(" kênh x "));
  Serial.print((unsigned long)scans);
  Serial.print(F(" vòng, thời gian "));
  Serial.print(dt);
  Serial.println(F(" us"));
  Serial.print(F("  Tổng: "));
  Serial.print(total, 1);
  Serial.print(F(" mẫu/s; mỗi kênh: "));
  Serial.print(total / n, 1);
  Serial.print(F(" mẫu/s; datasheet (Table 14): "));
  Serial.print(cyclingDatasheet[idx], 1);
  Serial.print(F(" -> "));
  Serial.print(100.0 * total / cyclingDatasheet[idx], 1);
  Serial.println(F("%"));

  Serial.println(F("  Kênh | Trung bình [V] | Min [V] | Max [V]"));
  for (uint8_t c = 0; c < n; c++) {
    double sum = 0;
    int32_t vmin = burstBuf[c], vmax = burstBuf[c];
    for (uint32_t s = 0; s < scans; s++) {
      int32_t v = burstBuf[s * n + c];
      sum += v;
      if (v < vmin) vmin = v;
      if (v > vmax) vmax = v;
    }
    Serial.print(F("  "));
    Serial.print(c);
    Serial.print(F("    | "));
    Serial.print(A.convertToVoltage((int32_t)(sum / scans)), 6);
    Serial.print(F(" | "));
    Serial.print(A.convertToVoltage(vmin), 6);
    Serial.print(F(" | "));
    Serial.println(A.convertToVoltage(vmax), 6);
  }
  Serial.println(F("--- Dữ liệu (V): mỗi dòng 1 vòng quét, các kênh cách nhau bằng tab ---"));
  for (uint32_t s = 0; s < scans; s++) {
    for (uint8_t c = 0; c < n; c++) {
      Serial.print(A.convertToVoltage(burstBuf[s * n + c]), 7);
      Serial.print(c < n - 1 ? '\t' : '\n');
    }
  }
  Serial.println(F("--- Hết dữ liệu ---"));
}

void setup() {
  Serial.begin(115200);  //Giá trị này không quan trọng nếu bạn dùng vi điều khiển có USB gốc (native USB)

  while (!Serial) {
    ;  //Chờ cho đến khi cổng serial sẵn sàng
  }

  Serial.println("ADS1256 - Custom Library Demo File by Curious Scientist - 2025-05-28");

#if defined(ARDUINO_ARCH_RP2040)  //Nếu dùng RP2040, cần khai báo các chân SPI
  //SỬA LỖI: trước đây luôn gọi SPI.xxx, sai nếu bật USE_SPI1. Dùng USE_SPI để đúng với bus được chọn.
  USE_SPI.setSCK(SPI_SCK);
  USE_SPI.setTX(SPI_MOSI);
  USE_SPI.setRX(SPI_MISO);
#endif

#if defined(USE_HSPI)      //Nếu dùng ESP32, cần khởi động SPI với chân MISO không phải chân "strapping"
  hspi.begin(14, 25, 13);  //SCK, MISO (an toàn), MOSI
#endif

  A.InitializeADC();  //Reset, STATUS=0x36 (BUFEN+ACAL), MUX=AIN0-AIN1, ADCON=0, DRATE=100SPS, SELFCAL

  //Cấu hình mặc định cho dự án: PGA x1, kênh vi sai AIN6-AIN7, 30000 SPS
  A.setPGA(PGA_1);
  A.setMUX(DIFF_6_7);
  A.setDRATE(DRATE_30000SPS);
  if (A.getDRDYTimeout()) {
    Serial.println(F("LỖI: chân DRDY không xuống thấp sau 5 giây. Kiểm tra dây DRDY (GP18), nguồn và thạch anh của ADS1256!"));
  }

  //Giá trị mong đợi sau khi khởi tạo
  expectedReg[0] = 0x36;
  expectedReg[1] = DIFF_6_7;
  expectedReg[2] = PGA_1;
  expectedReg[3] = DRATE_30000SPS;
  expectedReg[4] = 0xE0;  //mặc định: D3-D1 input, D0 output
  for (int i = 5; i <= 10; i++) expectedReg[i] = 0;
  verifyRegisters(-1);

  printHelp();
}

//Đọc 1 số nguyên sau lệnh. Trả về false (và đã báo lỗi) nếu hết thời gian chờ.
bool readInt(int& value) {
  if (!waitForSerialInput()) return false;
  value = Serial.parseInt();
  return true;
}

void loop() {
  if (Serial.available() > 0) {
    char commandCharacter = Serial.read();  //ta dùng các ký tự (chữ cái) để điều khiển khối switch-case

    switch (commandCharacter)  //dựa vào ký tự lệnh, ta quyết định phải làm gì
    {
      case '?':
      case 'h':
        printHelp();
        break;
      //--------------------------------------------------------------------------------------------------------
      case 's':  //SDATAC - Dừng đọc dữ liệu liên tục
        A.stopConversion();
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'L':  //Thực hiện tự hiệu chuẩn (self calibration)
        A.sendDirectCommand(SELFCAL);
        delay(20);  //chờ DRDY lên cao (bắt đầu hiệu chuẩn); readRegister sẽ chờ DRDY xuống thấp = hiệu chuẩn xong
        Serial.println(F("Đã gửi SELFCAL, đang chờ hiệu chuẩn xong..."));
        verifyRegisters(-1);
        if (A.getDRDYTimeout()) Serial.println(F("Lỗi: DRDY không xuống thấp sau khi hiệu chuẩn."));
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'G':  //Đọc liên tục 1 đầu vào
        if (!checkDrateForMode(MODE_STREAM)) break;
        while (Serial.read() != 's')  //Phép chuyển đổi bị dừng bởi 1 ký tự nhận được từ cổng serial
        {
          Serial.println(A.convertToVoltage(A.readSingleContinuous()), 8);
          if (A.getDRDYTimeout()) {
            Serial.println(F("Lỗi: DRDY không xuống thấp - dừng đo."));
            break;
          }
        }
        A.stopConversion();
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'C':  //Quét lần lượt các đầu vào đơn (A0+GND, A1+GND ... A7+GND)
        if (!checkDrateForMode(MODE_SCAN)) break;
        while (Serial.read() != 's') {
          float channels[8];
          for (int j = 0; j < 8; j++) {
            channels[j] = A.convertToVoltage(A.cycleSingle());
          }
          for (int i = 0; i < 8; i++) {
            Serial.print(channels[i], 8);
            if (i < 7) Serial.print("\t");
          }
          Serial.println();
          if (A.getDRDYTimeout()) {
            Serial.println(F("Lỗi: DRDY không xuống thấp - dừng đo."));
            break;
          }
        }
        A.stopConversion();
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'D':  //Quét lần lượt các đầu vào vi sai (A0+A1, A2+A3, A4+A5, A6+A7)
        if (!checkDrateForMode(MODE_SCAN)) break;
        while (Serial.read() != 's') {
          float channels[4];
          for (int j = 0; j < 4; j++) {
            channels[j] = A.convertToVoltage(A.cycleDifferential());
          }
          for (int i = 0; i < 4; i++) {
            Serial.print(channels[i], 8);
            if (i < 3) Serial.print("\t");
          }
          Serial.println();
          if (A.getDRDYTimeout()) {
            Serial.println(F("Lỗi: DRDY không xuống thấp - dừng đo."));
            break;
          }
        }
        A.stopConversion();
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'B':  //Kiểm tra tốc độ
        {
          if (!checkDrateForMode(MODE_BURST)) break;
          const long numberOfSamples = 30000;
          unsigned long startTime = micros();

          for (long i = 0; i < numberOfSamples; i++) {
            A.readSingleContinuous();  //ở đây ta chỉ thực hiện phép đọc, không in kết quả ra
          }

          unsigned long finishTime = micros() - startTime;
          A.stopConversion();

          if (A.getDRDYTimeout()) {
            Serial.println(F("Lỗi: DRDY không xuống thấp - kết quả không đáng tin."));
            break;
          }
          float measured = numberOfSamples * (1000000.0 / finishTime);
          float nominal = drateNominal[drateIndexFromValue(currentDrate)];
          Serial.print("Total conversion time for 30k samples: ");
          Serial.print(finishTime);
          Serial.println(" us");
          Serial.print("Sampling rate: ");
          Serial.print(measured, 3);
          Serial.print(" SPS (danh nghĩa ");
          Serial.print(nominal, 1);
          Serial.println(" SPS)");
          Serial.println(measured >= 0.98 * nominal ? F("=> ĐẠT: đọc kịp tốc độ của ADS1256.") : F("=> KHÔNG ĐẠT: đọc chậm hơn tốc độ ADS1256, có thể thiếu mẫu."));
        }
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'K':  //Đo nhanh vào RAM rồi in ra
        {
          if (!checkDrateForMode(MODE_BURST)) break;
          unsigned long startTime = micros();
          for (long i = 0; i < BURST_SAMPLES; i++) {
            burstBuf[i] = A.readSingleContinuous();
          }
          unsigned long finishTime = micros() - startTime;
          A.stopConversion();
          if (A.getDRDYTimeout()) {
            Serial.println(F("Lỗi: DRDY không xuống thấp - bỏ kết quả."));
            break;
          }
          float measured = BURST_SAMPLES * (1000000.0 / finishTime);
          float nominal = drateNominal[drateIndexFromValue(currentDrate)];
          double sum = 0;
          int32_t vmin = burstBuf[0], vmax = burstBuf[0];
          for (long i = 0; i < BURST_SAMPLES; i++) {
            sum += burstBuf[i];
            if (burstBuf[i] < vmin) vmin = burstBuf[i];
            if (burstBuf[i] > vmax) vmax = burstBuf[i];
          }
          Serial.print(F("Số mẫu: "));
          Serial.print(BURST_SAMPLES);
          Serial.print(F(", thời gian: "));
          Serial.print(finishTime);
          Serial.print(F(" us, tốc độ thực: "));
          Serial.print(measured, 1);
          Serial.print(F(" SPS (danh nghĩa "));
          Serial.print(nominal, 1);
          Serial.println(F(" SPS)"));
          Serial.println(measured >= 0.98 * nominal ? F("=> ĐẠT") : F("=> KHÔNG ĐẠT (đọc chậm hơn ADS1256, có thể thiếu mẫu)"));
          Serial.print(F("Trung bình [V]: "));
          Serial.print(A.convertToVoltage((int32_t)(sum / BURST_SAMPLES)), 8);
          Serial.print(F("  Min: "));
          Serial.print(A.convertToVoltage(vmin), 8);
          Serial.print(F("  Max: "));
          Serial.println(A.convertToVoltage(vmax), 8);
          Serial.println(F("--- Dữ liệu (V), mỗi dòng 1 mẫu ---"));
          for (long i = 0; i < BURST_SAMPLES; i++) {
            Serial.println(A.convertToVoltage(burstBuf[i]), 8);
          }
          Serial.println(F("--- Hết dữ liệu ---"));
        }
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'Q':
        runBufferedScan(muxSingleList, 8, true, MODE_BURST);
        break;
      case 'E':
        runBufferedScan(muxDiffList, 4, true, MODE_BURST);
        break;
      case 'X':
        runBufferedScan(muxSingleList, 8, false, MODE_NOSYNC);
        break;
      case 'Y':
        runBufferedScan(muxDiffList, 4, false, MODE_NOSYNC);
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'T':  //Kiểm tra kết nối serial
        Serial.println("The serial connection is OK!");
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'I':  //Inspect - in trạng thái toàn bộ các thanh ghi, kèm giải thích ý nghĩa
        printAllRegistersStatus();
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'a':  //1 phép chuyển đổi đơn lẻ
        rawConversion = A.readSingle();
        if (A.getDRDYTimeout()) {
          Serial.println(F("Lỗi: DRDY không xuống thấp - không đọc được."));
          break;
        }
        voltageValue = A.convertToVoltage(rawConversion);
        Serial.print("Single conversion result: ");
        Serial.println(voltageValue, 8);
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'M':  //set MUX - Cú pháp: "Ms<số>" (đơn) hoặc "Md<số>" (vi sai)
        {
          if (!waitForSerialInput()) break;
          inputMode = Serial.read();
          int muxValue;

          if (inputMode == 's') {
            if (!readInt(inputChannel)) break;
            if (inputChannel < 0 || inputChannel > 7) {
              Serial.println("Lỗi: Số kênh (single-ended) không hợp lệ. Chỉ chấp nhận 0-7.");
              break;
            }
            muxValue = singleEndedChannels[inputChannel];
          } else if (inputMode == 'd') {
            if (!readInt(inputChannel)) break;
            if (inputChannel < 0 || inputChannel > 3) {
              Serial.println("Lỗi: Số kênh (differential) không hợp lệ. Chỉ chấp nhận 0-3.");
              break;
            }
            muxValue = differentialChannels[inputChannel];
          } else {
            Serial.println("Lỗi: sau M phải là 's' (đơn) hoặc 'd' (vi sai), vd: Ms3 hoặc Md1.");
            break;
          }
          A.setMUX(muxValue);
          expectedReg[1] = muxValue;
          verifyRegisters(-1);
        }
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'P':  //Set PGA - Cú pháp: "P<số>" (0-6)
        {
          if (!readInt(pgaSelection)) break;
          if (pgaSelection < 0 || pgaSelection > 6) {
            Serial.println("Lỗi: Giá trị PGA không hợp lệ. Chỉ chấp nhận 0-6.");
            break;
          }
          A.setPGA(pgaValues[pgaSelection]);
          expectedReg[2] = (expectedReg[2] & 0xF8) | pgaValues[pgaSelection];
          Serial.print("PGA = x");
          Serial.println((int)pow(2, pgaSelection));
          verifyRegisters(-1);
        }
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'F':  //Set sampling frequency - Cú pháp: "F<số>" (0-15)
        {
          if (!readInt(drateSelection)) break;
          if (drateSelection < 0 || drateSelection > 15) {
            Serial.println("Lỗi: Giá trị tốc độ lấy mẫu không hợp lệ. Chỉ chấp nhận 0-15.");
            break;
          }
          A.setDRATE(drateValues[drateSelection]);
          expectedReg[3] = drateValues[drateSelection];
          Serial.print("Tốc độ lấy mẫu = ");
          Serial.println(drateNames[drateSelection]);
          verifyRegisters(-1);
          printRateUsage(drateSelection);
        }
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'R':  //read register - Cú pháp: "R<số>" (0-10)
        {
          if (!readInt(registerToRead)) break;
          if (registerToRead < 0 || registerToRead > 10) {
            Serial.println("Lỗi: Số thanh ghi không hợp lệ. Chỉ chấp nhận 0-10.");
            break;
          }
          Serial.print("Value of ");
          Serial.print(registers[registerToRead]);
          Serial.print(" register is: ");
          Serial.println(A.readRegister(registerToRead));
        }
        break;
      //--------------------------------------------------------------------------------------------------------
      case 'W':  //Write register - Cú pháp: "W<số_thanh_ghi> <giá_trị>"
        {
          if (!readInt(registerToWrite)) break;
          if (registerToWrite < 0 || registerToWrite > 10) {
            Serial.println("Lỗi: Số thanh ghi không hợp lệ. Chỉ chấp nhận 0-10.");
            break;
          }
          if (!readInt(registerValueToWrite)) break;
          if (registerValueToWrite < 0 || registerValueToWrite > 255) {
            Serial.println("Lỗi: Giá trị ghi không hợp lệ. Chỉ chấp nhận 0-255.");
            break;
          }
          //Khống chế các giá trị sẽ làm thư viện/chương trình hoạt động sai
          if (registerToWrite == 0 && (registerValueToWrite & 0x08)) {
            Serial.println("Lỗi: không cho phép đặt STATUS bit 3 (ORDER) = 1, thư viện chỉ hỗ trợ MSB trước.");
            break;
          }
          if (registerToWrite == 3 && drateIndexFromValue(registerValueToWrite) < 0) {
            Serial.println("Lỗi: giá trị DRATE không nằm trong bảng tốc độ chuẩn. Hãy dùng lệnh F<k>.");
            break;
          }

          A.writeRegister(registerToWrite, registerValueToWrite);
          expectedReg[registerToWrite] = registerValueToWrite;
          if (registerToWrite == 2) A.syncFromRegisters();  //cập nhật hệ số đổi ra Volt theo PGA mới
          verifyRegisters(registerToWrite);
          if (registerToWrite == 3) printRateUsage(drateIndexFromValue(currentDrate));
        }
        break;
        //--------------------------------------------------------------------------------------------------------
    }
  }
}
