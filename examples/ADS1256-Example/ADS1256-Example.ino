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
// 2) Trong hàm loop() (chạy liên tục, lặp đi lặp lại): đọc từng DÒNG lệnh gõ trong
//    "Serial Monitor" (kết thúc bằng Enter), vọng lại lệnh đã nhận ("> lệnh"), rồi thực
//    hiện hành động tương ứng (đo liên tục, đổi kênh, đổi tốc độ...).
//
// Bạn không cần hiểu sâu về SPI hay thanh ghi để dùng file này - chỉ cần mở
// Serial Monitor, đặt tốc độ 115200 baud, chọn kết thúc dòng "Newline" (hoặc "Both NL & CR")
// và gõ lệnh như trong bảng DANH SÁCH LỆNH (gõ ? để xem lại bảng;
// vd: gõ DRATE30K để đặt 30000 SPS, READ để in giải thích TẤT CẢ các thanh ghi).
// ===============================================================================================
//test
#include <ADS1256.h>
#if defined(ARDUINO_ARCH_RP2040)
#include <EEPROM.h>  //EEPROM giả lập trong flash của RP2040: lưu chế độ đo + cấu hình để chạy lại sau khi mất điện
#define HAS_SAVED_CFG
#endif

//Cấu trúc lưu trong flash. PHẢI đặt ở đầu file: Arduino tự sinh khai báo hàm trước hàm đầu tiên, các hàm bên dưới dùng kiểu này.
struct SavedCfg {
  uint32_t magic;
  uint8_t mode;     //'G', 'S', 'D' hoặc 0
  uint8_t autorun;  //1 = tự chạy lại sau khi khởi động
  uint8_t reg[4];   //STATUS, MUX, ADCON, DRATE
  uint8_t check;    //tổng kiểm tra XOR
};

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

int singleEndedChannels[8] = { SING_0, SING_1, SING_2, SING_3, SING_4, SING_5, SING_6, SING_7 };  //Mảng lưu trữ các kênh đơn đầu - single-ended 
int differentialChannels[4] = { DIFF_0_1, DIFF_2_3, DIFF_4_5, DIFF_6_7 };                         //Mảng lưu trữ các kênh vi sai - differential 

int pgaValues[7] = { PGA_1, PGA_2, PGA_4, PGA_8, PGA_16, PGA_32, PGA_64 };  //Mảng lưu trữ các thiết lập PGA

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

//ĐỌC LỆNH THEO DÒNG: lệnh nhiều ký tự (vd: DRATE30K, WRITE1 35) nên phải đọc tới khi gặp Enter.
//Hàm không chặn (không treo): mỗi lần gọi nhận các ký tự đang có, khi gặp Enter thì trả về true
//cùng với dòng lệnh đã bỏ khoảng trắng 2 đầu. Dòng quá dài (> 40 ký tự) bị bỏ và báo lỗi.
bool readLine(String& out) {
  static String buf;
  static bool overflow = false;
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      if (overflow) {
        overflow = false;
        buf = "";
        Serial.println(F("Lỗi: dòng lệnh quá dài, bị bỏ qua."));
        return false;
      }
      buf.trim();
      if (buf.length() == 0) continue;  //dòng trống (hoặc phần \n sau \r) -> bỏ qua
      out = buf;
      buf = "";
      return true;
    }
    if (buf.length() < 40) buf += c;
    else overflow = true;
  }
  return false;
}

//Dùng trong các vòng đo liên tục (G, S, D): kiểm tra xem người dùng đã gõ STOP + Enter chưa.
//Mọi dòng khác được vọng lại và nhắc người dùng gõ STOP.
bool stopRequested() {
  String line;
  if (!readLine(line)) return false;
  Serial.print(F("> "));
  Serial.println(line);
  String u = line;
  u.toUpperCase();
  if (u == "STOP") return true;
  Serial.println(F("Đang đo liên tục, gõ STOP rồi Enter để dừng."));
  return false;
}

//Đổi chuỗi hoàn toàn là số nguyên không dấu thành int. Trả về false nếu rỗng hoặc có ký tự lạ.
bool parseUInt(const String& s, int& value) {
  if (s.length() == 0 || s.length() > 5) return false;
  for (unsigned int i = 0; i < s.length(); i++) {
    if (s[i] < '0' || s[i] > '9') return false;
  }
  value = s.toInt();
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
//Gọi hàm này bằng cách gõ lệnh READ trong Serial Monitor.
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
enum MeasMode { MODE_STREAM = 0, MODE_SCAN, MODE_BURST, MODE_NOSYNC };
struct ModeRule {
  const char* name;
  int minIdx;
  int maxIdx;
};
const ModeRule modeRules[4] = {
  { "Đo liên tục 1 kênh, in từng mẫu (G)", 5, 15 },  //<= 1000 SPS: in float qua USB từng mẫu không theo kịp tốc độ cao
  { "Quét nhiều kênh, in từng vòng (S, D)", 5, 15 },  //<= 1000 SPS: như trên, và mỗi lần đổi kênh phải chờ bộ lọc ổn định
  { "Đo nhanh vào RAM (B, K, Q, E)", 0, 5 },          //>= 1000 SPS: để thời gian đo không quá ~40 s và đạt tốc độ cao
  { "Quét không SYNC (X, Y)", 0, 0 }                  //chỉ 30000 SPS (giới hạn trong code): các tốc độ thấp hơn không nhanh hơn cách có SYNC (xem Table 14/15)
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

//Cách gõ tốc độ trong lệnh DRATE<k>, tương ứng 1-1 với drateValues[] (parser còn chấp nhận 1K, 2K, 3K75, 7500, 15000, 30000...)
const char* drateArgs[16] = { "30K", "15K", "7K5", "3750", "2000", "1000", "500", "100", "60", "50", "30", "25", "15", "10", "5", "2.5" };

//Tìm chỉ số tốc độ từ chuỗi k của lệnh DRATE<k>. Trả về -1 nếu không hợp lệ.
//Hỗ trợ: số thường (2.5 ; 2,5 ; 100 ...) và ký hiệu K (7K5 = 7500, 15K = 15000, 3K75 = 3750).
int drateIndexFromText(String t) {
  t.trim();
  t.toUpperCase();
  t.replace(',', '.');
  if (t.length() == 0) return -1;
  double v = 0;
  int k = t.indexOf('K');
  if (k >= 0) {
    String left = t.substring(0, k);
    String right = t.substring(k + 1);
    int l = 0;
    if (left.length() == 0 || left.length() > 3 || right.length() > 3) return -1;
    for (unsigned int i = 0; i < left.length(); i++) if (left[i] < '0' || left[i] > '9') return -1;
    for (unsigned int i = 0; i < right.length(); i++) if (right[i] < '0' || right[i] > '9') return -1;
    l = left.toInt();
    v = l * 1000.0;
    if (right.length() > 0) v += (right.toInt() / pow(10.0, right.length())) * 1000.0;
  } else {
    int dots = 0;
    for (unsigned int i = 0; i < t.length(); i++) {
      if (t[i] == '.') dots++;
      else if (t[i] < '0' || t[i] > '9') return -1;
    }
    if (dots > 1 || t.length() > 8) return -1;
    v = t.toFloat();
  }
  for (int i = 0; i < 16; i++) {
    if (fabs(v - drateNominal[i]) < 0.01) return i;
  }
  return -1;
}

//In danh sách các tốc độ được phép của 1 chế độ
void printAllowedRates(int m) {
  for (int i = modeRules[m].minIdx; i <= modeRules[m].maxIdx; i++) {
    Serial.print(F("    DRATE"));
    Serial.print(drateArgs[i]);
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
  Serial.println(F("  Hãy đặt lại tốc độ bằng lệnh DRATE<k> với một trong các giá trị sau:"));
  printAllowedRates(m);
  return false;
}

//Chức năng của từng thanh ghi (cột "Chức năng" trong bảng kiểm tra)
const char* registerFunction[11] = {
  "trạng thái chung", "kênh đầu vào", "PGA, clock", "tốc độ lấy mẫu", "GPIO D0-D3",
  "offset (byte thấp)", "offset (byte giữa)", "offset (byte cao)",
  "full-scale (byte thấp)", "full-scale (byte giữa)", "full-scale (byte cao)"
};

//Giải thích ngắn ý nghĩa của 1 giá trị thanh ghi (cột "Mong đợi" và "Ý nghĩa")
String registerMeaning(int i, byte v) {
  switch (i) {
    case 0:
      return String("ACAL ") + (bitRead(v, 2) ? "ON" : "OFF") + ", BUFEN " + (bitRead(v, 1) ? "ON" : "OFF");
    case 1:
      return muxChannelName((v >> 4) & 0x0F) + "-" + muxChannelName(v & 0x0F);
    case 2:
      {
        uint8_t pgaCode = ((v & 0x07) > 6) ? 6 : (v & 0x07);  //mã 7 cũng là x64
        return String("PGA x") + String(1 << pgaCode) + ", CLKOUT " + String((v >> 5) & 0x03) + ", SDCS " + String((v >> 3) & 0x03);
      }
    case 3:
      {
        int idx = drateIndexFromValue(v);
        return idx >= 0 ? String(drateNames[idx]) : String("không rõ");
      }
    case 4:
      {
        String r = "D3-D0: ";
        for (int pin = 3; pin >= 0; pin--) {
          r += bitRead(v, pin + 4) ? "IN" : "OUT";
          if (pin > 0) r += ' ';
        }
        return r;
      }
    default:
      return String("= ") + String(v);
  }
}

void printHex8(byte v) {
  Serial.print(F("0x"));
  if (v < 0x10) Serial.print('0');
  Serial.print(v, HEX);
}

void printHex24(unsigned long v) {
  Serial.print(F("0x"));
  for (int sh = 20; sh >= 0; sh -= 4) Serial.print((v >> sh) & 0x0F, HEX);
}

//Đọc lại CHỈ các thanh ghi được chọn trong rowMask (bit i = thanh ghi i), so với giá trị mong đợi, in bảng kết quả.
//Cột: Thanh ghi | Chức năng | Mong đợi | Giá trị thanh ghi tương ứng | Giá trị đọc được | Ý nghĩa | Kết quả
//Trả về true nếu mọi thanh ghi đã đọc đều khớp (chỉ so các bit trong regMask[], bỏ qua ID/DRDY của STATUS và 4 bit thấp của IO).
bool verifyRegisters(uint16_t rowMask) {
  bool allOk = true;
  Serial.println(F("--- Đọc lại thanh ghi ADS1256 để kiểm tra ---"));
  Serial.println(F("Thanh ghi | Chức năng | Mong đợi | Giá trị thanh ghi tương ứng | Giá trị đọc được | Ý nghĩa | Kết quả"));
  for (int i = 0; i <= 10; i++) {
    if (!(rowMask & (1u << i))) continue;
    byte actual = (byte)A.readRegister(i);
    bool ok = (((actual ^ expectedReg[i]) & regMask[i]) == 0);
    if (i == 3) currentDrate = actual;
    Serial.print(registers[i]);
    Serial.print(F(" | "));
    Serial.print(registerFunction[i]);
    Serial.print(F(" | "));
    Serial.print(registerMeaning(i, expectedReg[i]));
    Serial.print(F(" | "));
    printHex8(expectedReg[i]);
    Serial.print(F(" | "));
    printHex8(actual);
    Serial.print(F(" | "));
    Serial.print(registerMeaning(i, actual));
    Serial.print(F(" | "));
    Serial.println(ok ? F("OK") : F("SAI!"));
    if (!ok) allOk = false;
  }
  if (!allOk) {
    Serial.println(F(">>> CẢNH BÁO: có thanh ghi KHÔNG khớp giá trị mong đợi! Kiểm tra dây SPI/nguồn/clock hoặc gửi lại lệnh."));
  }
  return allOk;
}

//================ CHỐNG ADS1256 TỰ RESET (watchdog thanh ghi) ================
//Nguyên nhân đã gặp: chip tự reset (nhiễu nguồn/SPI) -> thanh ghi về mặc định (STATUS 0x30, ADCON 0x20, DRATE 0xF0 = 30 kSPS)
//và ACAL bị TẮT. Nếu sau đó chỉ ghi lại DRATE mà không hiệu chuẩn, hệ số FSC/OFC vẫn của 30 kSPS
//-> đọc sai khuếch đại (vd: 1,17 V thay vì 0,81 V). Vì vậy: (1) mọi lần đổi DRATE đều chạy SELFCAL,
//(2) cứ mỗi WATCHDOG_MS lại đọc STATUS, ADCON, DRATE; lệch giá trị mong đợi thì cấu hình lại + SELFCAL + cảnh báo.
const byte TARGET_STATUS = 0x34;                 //ACAL bật (bit 2), BUFEN TẮT (bit 1) để đo sát 0 V khi đo đơn cực
const unsigned long WATCHDOG_MS = 3000;          //chu kỳ kiểm tra thanh ghi (ms)
unsigned long lastWatchdogMs = 0;
unsigned long adsResetCount = 0;                 //số lần phát hiện ADS1256 bị reset

//Tự hiệu chuẩn (SELFCAL) rồi ghi nhận hệ số OFC/FSC mới làm giá trị mong đợi.
//readRegister(DRATE) đầu tiên chỉ để chờ DRDY xuống thấp = hiệu chuẩn tự động do ghi DRATE (ACAL) đã xong.
void selfCalAndRecord() {
  A.readRegister(3);
  A.sendDirectCommand(SELFCAL);
  delay(20);  //chờ DRDY lên cao (bắt đầu hiệu chuẩn); readRegister bên dưới chờ DRDY xuống thấp = xong
  for (int i = 5; i <= 10; i++) expectedReg[i] = (byte)A.readRegister(i);
}

//Ghi lại toàn bộ cấu hình mong đợi vào chip rồi hiệu chuẩn lại (dùng khi phát hiện chip bị reset)
void restoreConfig() {
  A.stopConversion();
  for (int i = 0; i <= 4; i++) A.writeRegister(i, expectedReg[i]);  //STATUS, MUX, ADCON, DRATE, IO
  A.syncFromRegisters();  //cập nhật hệ số đổi ra Volt theo PGA
  currentDrate = expectedReg[3];
  selfCalAndRecord();
}

//Gọi thường xuyên (trong loop và trong các vòng đo liên tục). Chỉ làm việc khi đã quá WATCHDOG_MS.
//Trả về true nếu vừa phát hiện reset và đã cấu hình lại. Đang đo liên tục sẽ bị dừng ngắn (SDATAC) để đọc thanh ghi,
//lần đọc kế tiếp thư viện tự bật lại chế độ liên tục. Dòng cảnh báo bắt đầu bằng "!!!" để dễ lọc khỏi dữ liệu.
bool watchdogCheck() {
  if (millis() - lastWatchdogMs < WATCHDOG_MS) return false;
  A.stopConversion();
  byte st = (byte)A.readRegister(0);
  byte ad = (byte)A.readRegister(2);
  byte dr = (byte)A.readRegister(3);
  lastWatchdogMs = millis();
  if (A.getDRDYTimeout()) {
    Serial.print(F("!!! Cảnh báo (millis="));
    Serial.print(lastWatchdogMs);
    Serial.println(F("): DRDY không xuống thấp khi kiểm tra thanh ghi."));
    return false;
  }
  bool bad = (((st ^ expectedReg[0]) & regMask[0]) != 0) || (((ad ^ expectedReg[2]) & regMask[2]) != 0) || (dr != expectedReg[3]);
  if (!bad) return false;
  adsResetCount++;
  Serial.print(F("!!! ADS reset (millis="));
  Serial.print(lastWatchdogMs);
  Serial.print(F(", lần thứ "));
  Serial.print(adsResetCount);
  Serial.print(F("): STATUS="));
  printHex8(st);
  Serial.print(F(" ADCON="));
  printHex8(ad);
  Serial.print(F(" DRATE="));
  printHex8(dr);
  Serial.println(F(" lệch giá trị mong đợi -> cấu hình lại + SELFCAL"));
  restoreConfig();
  lastWatchdogMs = millis();
  Serial.println(F("!!! Đã cấu hình lại và hiệu chuẩn xong."));
  return true;
}

//================ LƯU CẤU HÌNH VÀ TỰ CHẠY LẠI SAU KHI MẤT ĐIỆN ================
//Lưu vào flash (EEPROM giả lập của RP2040): chế độ đo đang chạy (G/S/D, 0 = không chạy), STATUS, MUX, ADCON, DRATE và cờ tự chạy lại.
//CHỈ ghi flash khi người dùng đổi chế độ hoặc cấu hình VÀ nội dung thực sự khác bản đã lưu (flash chịu được ~100.000 lần ghi).
//Khi khởi động: nạp lại cấu hình, nếu có chế độ đang chạy và AUTORUN bật thì tự đo lại. Lệnh STOP xóa chế độ đã lưu.
const uint32_t CFG_MAGIC = 0xADC12561;
char runMode = 0;       //chế độ đo đang chạy: 0, 'G', 'S', 'D'
bool autorunOn = true;  //tự chạy lại chế độ cuối cùng sau khi khởi động/mất điện

uint8_t cfgChecksum(const SavedCfg& c) {
  const uint8_t* b = (const uint8_t*)&c;
  uint8_t x = 0x5A;
  for (size_t i = 0; i < sizeof(SavedCfg) - 1; i++) x ^= b[i];
  return x;
}

bool loadSavedCfg(SavedCfg& c) {
#ifdef HAS_SAVED_CFG
  EEPROM.get(0, c);
  return c.magic == CFG_MAGIC && c.check == cfgChecksum(c);
#else
  return false;
#endif
}

void saveConfig() {
#ifdef HAS_SAVED_CFG
  SavedCfg n;
  memset(&n, 0, sizeof(n));
  n.magic = CFG_MAGIC;
  n.mode = runMode;
  n.autorun = autorunOn ? 1 : 0;
  for (int i = 0; i < 4; i++) n.reg[i] = expectedReg[i];
  n.check = cfgChecksum(n);
  SavedCfg old;
  if (loadSavedCfg(old) && memcmp(&old, &n, sizeof(n)) == 0) return;  //không đổi -> không ghi flash
  EEPROM.put(0, n);
  EEPROM.commit();
#endif
}

//Khôi phục toàn bộ ADS1256 khi chip mất nguồn/treo (DRDY không xuống thấp): reset cứng bằng chân RESET rồi nạp lại cấu hình mong đợi.
void recoverADC() {
  Serial.print(F("!!! Khôi phục ADS1256 (millis="));
  Serial.print(millis());
  Serial.println(F("): reset cứng + cấu hình lại"));
  A.stopConversion();
  A.InitializeADC();
  A.writeRegister(0, expectedReg[0]);
  restoreConfig();
  A.getDRDYTimeout();  //xóa cờ timeout cũ
  lastWatchdogMs = millis();
}

void printHelp() {
  Serial.println();
  Serial.println(F("================ DANH SÁCH LỆNH (gõ lệnh rồi Enter) ================"));
  Serial.println(F(" ?         : in lại bảng này"));
  Serial.println(F(" READ      : đọc và giải thích TẤT CẢ thanh ghi"));
  Serial.println(F("--- CẤU HÌNH (sau mỗi lệnh chương trình tự đọc lại thanh ghi liên quan để kiểm tra) ---"));
  Serial.println(F(" Ms<k>     : chọn kênh đơn AINk-AINCOM, k = 0..7        (vd: Ms3)"));
  Serial.println(F(" Md<k>     : chọn kênh vi sai, k = 0..3 (0=AIN0-1, 1=AIN2-3, 2=AIN4-5, 3=AIN6-7)"));
  Serial.println(F(" PGA<k>    : đặt PGA, k = 1, 2, 4, 8, 16, 32, 64        (vd: PGA4)"));
  Serial.println(F(" DRATE<k>  : tốc độ lấy mẫu, k = 2.5; 5; 10; 15; 25; 30; 50; 60; 100; 500; 1000; 2000; 3750; 7K5; 15K; 30K"));
  Serial.println(F(" WRITE<n> <v> : ghi giá trị v (0..255, thập phân) vào thanh ghi n = 0..10, vd: WRITE1 35"));
  Serial.println(F("             (n: 0=STATUS 1=MUX 2=ADCON 3=DRATE 4=IO 5-7=OFC 8-10=FSC)"));
  Serial.println(F(" AUTORUN ON/OFF: bật/tắt tự chạy lại chế độ đo cuối cùng (G/S/D) sau khi mất điện/reset (lưu trong flash)"));
  Serial.println(F(" SELFCAL   : tự hiệu chuẩn (lệnh DRATE<k> cũng tự chạy SELFCAL sau khi đổi tốc độ)"));
  Serial.println(F("--- ĐO (không kiểm tra thanh ghi; chỉ kiểm tra tốc độ hiện tại có phù hợp chế độ đo) ---"));
  Serial.println(F(" G         : đo liên tục 1 kênh, in từng mẫu; gõ STOP để dừng"));
  Serial.println(F(" S         : quét 8 kênh đơn AIN0..7, in mỗi vòng 1 dòng; STOP dừng"));
  Serial.println(F(" D         : quét 4 kênh vi sai, in mỗi vòng 1 dòng; STOP dừng"));
  Serial.println(F(" B         : thử tốc độ: đọc 3000 mẫu, không in, báo SPS thực"));
  Serial.println(F(" Q         : quét 8 kênh đơn vào RAM (có SYNC, chuẩn datasheet), in thống kê + dữ liệu"));
  Serial.println(F(" E         : quét 4 kênh vi sai vào RAM (có SYNC)"));
  Serial.println(F(" X / Y     : như Q / E nhưng KHÔNG SYNC/WAKEUP."));
  Serial.println(F("             Kiểm tra rò kênh: so trung bình từng kênh giữa Q và X khi các kênh có điện áp khác nhau."));
  Serial.print(F(" K         : đo nhanh "));
  Serial.print(BURST_SAMPLES);
  Serial.println(F(" mẫu vào RAM rồi in ra (cách đo 30 kSPS)"));
  Serial.println(F(" STOP      : dừng đo liên tục"));
  Serial.println(F("Lưu ý: 30 kSPS chỉ đạt khi đo 1 kênh (lệnh B hoặc K); quét nhiều kênh tối đa ~4374 mẫu/s cộng dồn (lệnh Q/E). Điện áp đầu vào mỗi chân phải nằm trong 0..3 V khi BUFEN bật."));
  Serial.println(F("Mỗi lệnh được vọng lại dạng \"> lệnh\". Lệnh đo không hợp với tốc độ hiện tại sẽ báo lỗi và cho biết các DRATE<k> dùng được."));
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

void runStream(char m);  //khai báo trước, định nghĩa bên dưới

void setup() {
#ifdef HAS_SAVED_CFG
  EEPROM.begin(64);  //vùng EEPROM giả lập trong flash
#endif
  Serial.begin(115200);  //Giá trị này không quan trọng nếu bạn dùng vi điều khiển có USB gốc (native USB)

  //Chờ tối đa 2 giây cho cổng serial. KHÔNG chờ vô hạn: khi cấp nguồn mà không có máy tính, Pico vẫn phải chạy đo tiếp.
  {
    unsigned long t0 = millis();
    while (!Serial && millis() - t0 < 2000) {
      ;
    }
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
  A.writeRegister(0, TARGET_STATUS);  //STATUS = 0x34: giữ ACAL, TẮT BUFEN (đo đơn cực sát 0 V)

  //Cấu hình mặc định cho dự án: PGA x1, kênh vi sai AIN6-AIN7, 30000 SPS
  expectedReg[0] = TARGET_STATUS;
  expectedReg[1] = DIFF_6_7;
  expectedReg[2] = PGA_1;
  expectedReg[3] = DRATE_30000SPS;
  expectedReg[4] = 0xE0;  //mặc định: D3-D1 input, D0 output
  for (int i = 5; i <= 10; i++) expectedReg[i] = 0;

  //Nếu flash có cấu hình đã lưu (từ lần chạy trước, kể cả trước khi mất điện) thì dùng lại
  char resumeMode = 0;
  SavedCfg sc;
  if (loadSavedCfg(sc) && drateIndexFromValue(sc.reg[3]) >= 0) {
    for (int i = 0; i < 4; i++) expectedReg[i] = sc.reg[i];
    autorunOn = sc.autorun != 0;
    if (autorunOn && (sc.mode == 'G' || sc.mode == 'S' || sc.mode == 'D')) resumeMode = sc.mode;
    Serial.println(F("Đã nạp cấu hình lưu trong flash."));
  }
  restoreConfig();  //ghi STATUS, MUX, ADCON, DRATE, IO vào chip + SELFCAL ở đúng tốc độ
  if (A.getDRDYTimeout()) {
    Serial.println(F("LỖI: chân DRDY không xuống thấp sau 5 giây. Kiểm tra dây DRDY (GP18), nguồn và thạch anh của ADS1256!"));
  }

  verifyRegisters(0x1F);  //STATUS, MUX, ADCON, DRATE, IO
  lastWatchdogMs = millis();

  printHelp();
  saveConfig();  //chỉ ghi flash nếu khác bản đã lưu (lần đầu chạy sẽ ghi cấu hình mặc định)

  if (resumeMode) {
    Serial.print(F("Tự chạy lại chế độ đo cuối cùng: "));
    Serial.println(resumeMode);
    runStream(resumeMode);
  }
}

//Đo liên tục chế độ G / S / D cho tới khi nhận lệnh STOP. Dùng cho cả lệnh gõ tay và tự chạy lại sau khi khởi động.
//- Chế độ đang chạy được lưu vào flash (chỉ khi thay đổi) để tự chạy lại sau khi mất điện.
//- Mất kết nối USB/serial KHÔNG làm dừng đo (chỉ STOP mới dừng). Chip bị reset thì watchdog cấu hình lại và đo tiếp.
//- DRDY không xuống thấp (chip mất nguồn/treo) -> reset cứng + cấu hình lại rồi đo tiếp, không thoát vòng đo.
void runStream(char m) {
  if (!checkDrateForMode(m == 'G' ? MODE_STREAM : MODE_SCAN)) return;
  runMode = m;
  saveConfig();
  lastWatchdogMs = millis();
  while (!stopRequested()) {  //dừng khi nhận dòng "STOP"
    watchdogCheck();
    if (m == 'G') {
      Serial.println(A.convertToVoltage(A.readSingleContinuous()), 8);
    } else {
      const int n = (m == 'S') ? 8 : 4;
      float channels[8];
      for (int j = 0; j < n; j++) {
        channels[j] = A.convertToVoltage(m == 'S' ? A.cycleSingle() : A.cycleDifferential());
      }
      if (!A.getDRDYTimeout()) {
        for (int i = 0; i < n; i++) {
          Serial.print(channels[i], 8);
          if (i < n - 1) Serial.print("\t");
        }
        Serial.println();
      } else {
        Serial.println(F("!!! DRDY không xuống thấp."));
        recoverADC();
      }
      continue;
    }
    if (A.getDRDYTimeout()) {
      Serial.println(F("!!! DRDY không xuống thấp."));
      recoverADC();
    }
  }
  A.stopConversion();
  runMode = 0;
  saveConfig();  //người dùng chủ động dừng -> không tự chạy lại
}

//Xử lý 1 dòng lệnh đã nhận (line đã bỏ khoảng trắng 2 đầu). Lệnh không phân biệt chữ hoa/thường.
//Khớp CẢ DÒNG nên "S" (quét 8 kênh) và "STOP" không bị nhầm với nhau.
void handleCommand(const String& line) {
  String u = line;
  u.toUpperCase();

  if (u == "?") {
    printHelp();
  } else if (u == "STOP") {
    A.stopConversion();  //SDATAC - dừng đọc dữ liệu liên tục (khi không đo thì không có tác dụng gì thêm)
    runMode = 0;
    saveConfig();  //STOP = người dùng chủ động dừng -> lần khởi động sau không tự đo
    Serial.println(F("Đã gửi SDATAC (STOP)."));
  } else if (u == "READ") {
    printAllRegistersStatus();
  } else if (u == "SELFCAL") {
    unsigned long before[2];
    for (int g = 0; g < 2; g++) {  //g=0: OFC (thanh ghi 5-7), g=1: FSC (thanh ghi 8-10)
      before[g] = 0;
      for (int b = 2; b >= 0; b--) before[g] = (before[g] << 8) | (byte)A.readRegister(5 + 3 * g + b);
    }
    A.sendDirectCommand(SELFCAL);
    delay(20);  //chờ DRDY lên cao (bắt đầu hiệu chuẩn); readRegister sẽ chờ DRDY xuống thấp = hiệu chuẩn xong
    Serial.println(F("Đang tự hiệu chuẩn..."));
    Serial.println(F("--- Đọc lại thanh ghi ADS1256 để kiểm tra ---"));
    Serial.println(F("Thanh ghi | Chức năng | Mong đợi | Giá trị thanh ghi tương ứng | Giá trị đọc được | Ý nghĩa | Kết quả"));
    for (int g = 0; g < 2; g++) {
      unsigned long after = 0;
      for (int b = 2; b >= 0; b--) {
        byte v = (byte)A.readRegister(5 + 3 * g + b);
        expectedReg[5 + 3 * g + b] = v;  //hệ số hiệu chuẩn do chip tự tính, ghi nhận làm giá trị mong đợi mới
        after = (after << 8) | v;
      }
      Serial.print(g == 0 ? F("OFC0-2") : F("FSC0-2"));
      Serial.print(g == 0 ? F(" | hệ số offset 24 bit | tự cập nhật | - | ") : F(" | hệ số full-scale 24 bit | tự cập nhật | - | "));
      printHex24(after);
      Serial.print(F(" | "));
      if (g == 0) {
        long sv = (after & 0x800000) ? (long)after - 0x1000000L : (long)after;  //OFC là số có dấu 24 bit
        Serial.print(sv);
      } else {
        Serial.print(after);
      }
      Serial.print(F(" (trước: "));
      printHex24(before[g]);
      Serial.print(F(") | "));
      Serial.println(after != before[g] ? F("ĐÃ CẬP NHẬT") : F("KHÔNG ĐỔI"));
    }
    if (A.getDRDYTimeout()) Serial.println(F("Lỗi: DRDY không xuống thấp sau khi hiệu chuẩn."));
  } else if (u == "G" || u == "S" || u == "D") {  //G: 1 đầu vào liên tục; S: quét 8 đầu đơn; D: quét 4 cặp vi sai
    runStream(u[0]);
  } else if (u.startsWith("AUTORUN")) {  //AUTORUN ON / OFF: bật/tắt tự chạy lại chế độ cuối cùng sau khi mất điện/reset
    String a = u.substring(7);
    a.trim();
    if (a == "ON") autorunOn = true;
    else if (a == "OFF") autorunOn = false;
    else if (a.length() > 0) {
      Serial.println(F("Lỗi: cú pháp là AUTORUN ON hoặc AUTORUN OFF."));
      return;
    }
    saveConfig();
    Serial.print(F("Tự chạy lại sau khi mất điện: "));
    Serial.print(autorunOn ? F("BẬT") : F("TẮT"));
    Serial.print(F(" (chế độ đã lưu: "));
    Serial.print(runMode ? String(runMode) : String("không"));
    Serial.println(F(")"));
  } else if (u == "B") {  //Kiểm tra tốc độ
    if (!checkDrateForMode(MODE_BURST)) return;
    const long numberOfSamples = 3000;
    unsigned long startTime = micros();

    for (long i = 0; i < numberOfSamples; i++) {
      A.readSingleContinuous();  //ở đây ta chỉ thực hiện phép đọc, không in kết quả ra
    }

    unsigned long finishTime = micros() - startTime;
    A.stopConversion();

    if (A.getDRDYTimeout()) {
      Serial.println(F("Lỗi: DRDY không xuống thấp - kết quả không đáng tin."));
      return;
    }
    float measured = numberOfSamples * (1000000.0 / finishTime);
    float nominal = drateNominal[drateIndexFromValue(currentDrate)];
    Serial.print(F("Thời gian đọc "));
    Serial.print(numberOfSamples);
    Serial.print(F(" mẫu: "));
    Serial.print(finishTime);
    Serial.println(F(" us"));
    Serial.print(F("Tốc độ thực: "));
    Serial.print(measured, 3);
    Serial.print(F(" SPS (danh nghĩa "));
    Serial.print(nominal, 1);
    Serial.println(F(" SPS)"));
    Serial.println(measured >= 0.98 * nominal ? F("=> ĐẠT: đọc kịp tốc độ của ADS1256.") : F("=> KHÔNG ĐẠT: đọc chậm hơn tốc độ ADS1256, có thể thiếu mẫu."));
  } else if (u == "K") {  //Đo nhanh vào RAM rồi in ra
    if (!checkDrateForMode(MODE_BURST)) return;
    unsigned long startTime = micros();
    for (long i = 0; i < BURST_SAMPLES; i++) {
      burstBuf[i] = A.readSingleContinuous();
    }
    unsigned long finishTime = micros() - startTime;
    A.stopConversion();
    if (A.getDRDYTimeout()) {
      Serial.println(F("Lỗi: DRDY không xuống thấp - bỏ kết quả."));
      return;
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
  } else if (u == "Q") {
    runBufferedScan(muxSingleList, 8, true, MODE_BURST);
  } else if (u == "E") {
    runBufferedScan(muxDiffList, 4, true, MODE_BURST);
  } else if (u == "X") {
    runBufferedScan(muxSingleList, 8, false, MODE_NOSYNC);
  } else if (u == "Y") {
    runBufferedScan(muxDiffList, 4, false, MODE_NOSYNC);
  } else if (u.startsWith("MS") || u.startsWith("MD")) {  //set MUX - "Ms<số>" (đơn, 0-7) hoặc "Md<số>" (vi sai, 0-3)
    bool single = (u[1] == 'S');
    int ch;
    if (!parseUInt(u.substring(2), ch)) {
      Serial.println(F("Lỗi: cú pháp là Ms<k> (k=0..7) hoặc Md<k> (k=0..3), vd: Ms3, Md1."));
      return;
    }
    if (ch > (single ? 7 : 3)) {
      Serial.println(single ? F("Lỗi: số kênh (single-ended) không hợp lệ. Chỉ chấp nhận 0-7.") : F("Lỗi: số kênh (differential) không hợp lệ. Chỉ chấp nhận 0-3."));
      return;
    }
    int muxValue = single ? singleEndedChannels[ch] : differentialChannels[ch];
    A.setMUX(muxValue);
    expectedReg[1] = muxValue;
    verifyRegisters(1u << 1);
    saveConfig();
  } else if (u.startsWith("PGA")) {  //Set PGA - "PGA<k>", k = 1, 2, 4, 8, 16, 32, 64
    int gain;
    if (!parseUInt(u.substring(3), gain)) {
      Serial.println(F("Lỗi: cú pháp là PGA<k>, k = 1, 2, 4, 8, 16, 32, 64. Vd: PGA4."));
      return;
    }
    int sel = -1;
    for (int i = 0; i < 7; i++) {
      if (gain == (1 << i)) sel = i;
    }
    if (sel < 0) {
      Serial.println(F("Lỗi: giá trị PGA không hợp lệ. Chỉ chấp nhận 1, 2, 4, 8, 16, 32, 64."));
      return;
    }
    A.setPGA(pgaValues[sel]);
    expectedReg[2] = (expectedReg[2] & 0xF8) | pgaValues[sel];
    verifyRegisters(1u << 2);
    saveConfig();
  } else if (u.startsWith("DRATE")) {  //Set sampling frequency - "DRATE<k>", vd: DRATE2.5, DRATE100, DRATE7K5, DRATE30K
    int sel = drateIndexFromText(u.substring(5));
    if (sel < 0) {
      Serial.println(F("Lỗi: cú pháp là DRATE<k>, k = 2.5; 5; 10; 15; 25; 30; 50; 60; 100; 500; 1000; 2000; 3750; 7K5; 15K; 30K."));
      return;
    }
    A.setDRATE(drateValues[sel]);
    expectedReg[3] = drateValues[sel];
    selfCalAndRecord();  //hệ số hiệu chuẩn chỉ đúng ở tốc độ lúc hiệu chuẩn -> luôn SELFCAL sau khi đổi DRATE
    Serial.println(F("Đã chạy SELFCAL sau khi đổi tốc độ."));
    verifyRegisters(1u << 3);
    saveConfig();
  } else if (u.startsWith("WRITE")) {  //Write register - "WRITE<n> <v>" (n = 0..10, v = 0..255)
    int reg = -1, val = -1;
    if (sscanf(u.c_str() + 5, "%d %d", &reg, &val) != 2) {
      Serial.println(F("Lỗi: cú pháp là WRITE<n> <v>, vd: WRITE1 35."));
      return;
    }
    if (reg < 0 || reg > 10) {
      Serial.println(F("Lỗi: số thanh ghi không hợp lệ. Chỉ chấp nhận 0-10."));
      return;
    }
    if (val < 0 || val > 255) {
      Serial.println(F("Lỗi: giá trị ghi không hợp lệ. Chỉ chấp nhận 0-255."));
      return;
    }
    //Khống chế các giá trị sẽ làm thư viện/chương trình hoạt động sai
    if (reg == 0 && (val & 0x08)) {
      Serial.println(F("Lỗi: không cho phép đặt STATUS bit 3 (ORDER) = 1, thư viện chỉ hỗ trợ MSB trước."));
      return;
    }
    if (reg == 3 && drateIndexFromValue(val) < 0) {
      Serial.println(F("Lỗi: giá trị DRATE không nằm trong bảng tốc độ chuẩn. Hãy dùng lệnh DRATE<k>."));
      return;
    }
    A.writeRegister(reg, val);
    expectedReg[reg] = val;
    if (reg == 2) A.syncFromRegisters();  //cập nhật hệ số đổi ra Volt theo PGA mới
    verifyRegisters(1u << reg);
    if (reg <= 3) saveConfig();
  } else {
    Serial.println(F("Lệnh không hợp lệ. Gõ ? để xem danh sách lệnh."));
  }
}

void loop() {
  watchdogCheck();  //kiểm tra định kỳ cả khi đang rảnh
  String line;
  if (readLine(line)) {
    Serial.print(F("> "));  //vọng lại lệnh đã nhận để biết chắc đã gửi
    Serial.println(line);
    handleCommand(line);
  }
}
