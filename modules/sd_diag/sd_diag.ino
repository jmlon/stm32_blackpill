// MicroSD diagnostic: the microsd_fat sequence, printing the SD library's
// internal state after each step ("@@" lines).
#include <Arduino.h>
#include <SPI.h>
#define private public  // diagnostic only: read the library's internals
#include <SD.h>
#undef private

constexpr uint32_t SD_CS_PIN = PB12;
constexpr uint32_t SD_SPI_CLOCK_HZ = 400000;        // Using 4Mhz causes errors reading/writing the SD card
constexpr char DEMO_FILE[] = "demo2985.txt";

// The STM32 SD library uses the global SPI object. Remap it to SPI2 pins
// before SD.begin() initializes the bus.

// err: last SD_CARD_ERROR_* (sticky). block/dirty: the one-sector cache.
// first: first byte of the cached sector.
void probe(const char *step) {
  Serial.print("@@ ");
  Serial.print(step);
  Serial.print(": err=0x");
  Serial.print(SD.card.errorCode(), HEX);
  Serial.print(" data=0x");
  Serial.print(SD.card.errorData(), HEX);
  Serial.print(" block=");
  Serial.print(SdVolume::cacheBlockNumber_);
  Serial.print(" dirty=");
  Serial.print(SdVolume::cacheDirty_);
  Serial.print(" first=0x");
  Serial.println(SdVolume::cacheBuffer_.data[0], HEX);
}

bool listRootDir(const char *label) {
  File root = SD.open("/");
  if (!root) {
    Serial.print("Could not open root directory (");
    Serial.print(label);
    Serial.println(")");
    return false;
  }

  Serial.print("Root directory (");
  Serial.print(label);
  Serial.println("):");

  int count = 0;
  while (count < 20) {
    File entry = root.openNextFile();
    if (!entry) {
      break;
    }
    Serial.print("  ");
    Serial.print(entry.name());
    if (entry.isDirectory()) {
      Serial.println(" (dir)");
    } else {
      Serial.print(" (");
      Serial.print(entry.size());
      Serial.println(" bytes)");
    }
    entry.close();
    count++;
  }

  if (count == 0) {
    Serial.println("  (empty)");
  }

  root.close();
  return true;
}

bool writeDemoFile() {
  Serial.print("SD.exists(");
  Serial.print(DEMO_FILE);
  Serial.print(") before write: ");
  Serial.println(SD.exists(DEMO_FILE) ? "true" : "false");

  File file = SD.open(DEMO_FILE, FILE_WRITE);
  probe("open for write");
  if (!file) {
    Serial.print("Could not open ");
    Serial.print(DEMO_FILE);
    Serial.println(" for writing");
    return false;
  }

  file.clearWriteError();
  size_t n1 = file.println("STM32F411 Black Pill MicroSD demo");
  size_t n2 = file.println("This line was written over SPI2.");
  probe("println");
  int writeErr = file.getWriteError();

  Serial.print("Write line1 bytes=");
  Serial.print(n1);
  Serial.print(", line2 bytes=");
  Serial.print(n2);
  Serial.print(", getWriteError=");
  Serial.println(writeErr);

  Serial.print("Before flush: position=");
  Serial.print(file.position());
  Serial.print(", size=");
  Serial.println(file.size());

  file.flush();
  probe("flush");
  int flushErr = file.getWriteError();

  Serial.print("After flush: position=");
  Serial.print(file.position());
  Serial.print(", size=");
  Serial.print(file.size());
  Serial.print(", getWriteError=");
  Serial.println(flushErr);

  if (n1 == 0 || n2 == 0 || writeErr != 0 || flushErr != 0) {
    Serial.println("Write failed (error reported by File write/flush).");
    file.close();
    return false;
  }

  file.close();
  probe("close");
  Serial.print("Wrote ");
  Serial.println(DEMO_FILE);

  Serial.print("SD.exists(");
  Serial.print(DEMO_FILE);
  Serial.print(") after close: ");
  Serial.println(SD.exists(DEMO_FILE) ? "true" : "false");
  return true;
}

bool readDemoFile() {
  Serial.print("SD.exists(");
  Serial.print(DEMO_FILE);
  Serial.print(") before read: ");
  Serial.println(SD.exists(DEMO_FILE) ? "true" : "false");

  File file = SD.open(DEMO_FILE, FILE_READ);
  if (!file) {
    Serial.print("Could not open ");
    Serial.print(DEMO_FILE);
    Serial.println(" for reading");
    return false;
  }

  uint32_t expectedSize = file.size();
  Serial.print("Contents of ");
  Serial.print(DEMO_FILE);
  Serial.print(" (");
  Serial.print(expectedSize);
  Serial.println(" bytes expected):");

  uint32_t bytesRead = 0;
  bool readError = false;
  while (file.available()) {
    int c = file.read();
    if (c < 0) {
      Serial.println();
      Serial.print("Read error at byte ");
      Serial.println(bytesRead);
      readError = true;
      break;
    }
    Serial.write(static_cast<uint8_t>(c));
    bytesRead++;
  }
  file.close();

  Serial.print("Read ");
  Serial.print(bytesRead);
  Serial.print(" of ");
  Serial.print(expectedSize);
  Serial.println(" bytes");
  Serial.println("--- end of file ---");
  return !readError && (bytesRead == expectedSize);
}

bool removeDemoFile() {
  if (!SD.remove(DEMO_FILE)) {
    Serial.print("Could not remove ");
    Serial.println(DEMO_FILE);
    return false;
  }

  Serial.print("Removed ");
  Serial.println(DEMO_FILE);

  bool stillExists = SD.exists(DEMO_FILE);
  Serial.print("SD.exists(");
  Serial.print(DEMO_FILE);
  Serial.print(") after remove: ");
  Serial.println(stillExists ? "true" : "false");
  return !stillExists;
}

void setup() {
  Serial.begin(115200);
  // Wait until the serial monitor is ready
  while (!Serial) {
    delay(10);
  }
  Serial.println();
  Serial.println("MicroSD FAT demo");

  SPI.setMOSI(PB15);
  SPI.setMISO(PB14);
  SPI.setSCLK(PB13);

  Serial.print("Initializing SD at ");
  Serial.print(SD_SPI_CLOCK_HZ);
  Serial.print(" Hz, CS=");
  Serial.println(SD_CS_PIN);

  // SD.begin(clock, chip-select), in Hz and pin number respectively.
  if (!SD.begin(SD_SPI_CLOCK_HZ, SD_CS_PIN)) {
    Serial.println("SD initialization failed. Check wiring and FAT format.");
    return;
  }

  Serial.println("SD initialization succeeded");
  probe("begin");

  listRootDir("before write");
  probe("list before write");
  bool wrote = writeDemoFile();
  probe("write done");
  listRootDir("after write");
  probe("list after write");

  if (wrote && readDemoFile()) {
    removeDemoFile();
    listRootDir("after remove");
  }
}

void loop() {
  // The write/read/remove demonstration runs once at startup.
}
