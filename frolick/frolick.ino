#include "ArduinoGraphics.h"
#include "Arduino_LED_Matrix.h"

#include <Arduino.h>
#include <cstddef>        // for std::byte
#include <memory>         // for std::make_unique
#include <vector>         // for std::vector
#include <bitset>         // for std::bitset

enum Mode {
  PULSE,
  PLOT,
  EXCHANGE,
  CAPACITY_RX,
  CAPACITY_TX
};

Mode currentMode = EXCHANGE;  // default mode

const int LASER_TTL_PIN = 2; 
const int RX_PIN       = A0; 
const uint32_t BITRATE = 2500; // 500 for fully stable, 2500 for startup delay
const uint32_t T_US    = 1000000ul / BITRATE;

// Receiver threshold at 2.5V (assuming 10-bit ADC, 0-5V)
uint16_t rx_thresh = 2.5 * 1024 / 5.0; 

const uint16_t PREAMBLE_PATTERN = 0xAAAA; // 0b1010_1010_1010_1010 (0xAAAA) [clock]
const uint8_t PREAMBLE_LEN      = 16;

const size_t TX_BUFFER_SIZE = 1024;
size_t tx_buffer_idx = 0;
std::bitset<TX_BUFFER_SIZE> tx_buffer;

const size_t SH_TEST_BITS = 250;

ArduinoLEDMatrix matrix;

void setup() {
  pinMode(LASER_TTL_PIN, OUTPUT);
  pinMode(RX_PIN, INPUT);
  Serial.begin(115200);
  matrix.begin();
  randomSeed(analogRead(A1)); // Use an unconnected analog pin for random seed
}

void generateAndSendRandomBits() {
  Serial.println("Sending " + String(SH_TEST_BITS) + " random bits");
  
  // Generate and send bits one at a time
  for (size_t i = 0; i < SH_TEST_BITS; i++) {
    // bool bit = i == 0 ? 1 : random(2) == 1;  // Generate random bit
    bool bit = i % 2 == 0;
    Serial.print(bit ? "1" : "0");
    sendManch(bit);  // Send directly using Manchester encoding
  }
  Serial.println();
  tx_flush();
  Serial.println("\nTransmission complete");
}

void loop() {
  String msg = readSerial();
  if (msg.length() > 0) {
    // Handle mode switching commands4
    if (msg == "!pulse") {
      currentMode = PULSE;
      Serial.println("Switched to PULSE mode");
    } else if (msg == "!plot") {
      currentMode = PLOT;
      Serial.println("Switched to PLOT mode");
    } else if (msg == "!ex") {
      currentMode = EXCHANGE;
      Serial.println("Switched to EXCHANGE mode");
    } else if (msg == "!shrx") {
      currentMode = CAPACITY_RX;
      Serial.println("Switched to CAPACITY-RX mode");
    } else if (msg == "!shtx") {
      currentMode = CAPACITY_TX;
      Serial.println("Switched to CAPACITY-TX mode");
      generateAndSendRandomBits();
    } else if (currentMode == EXCHANGE) {
      sendString(msg);
    }
  }
  
  // Handle different modes
  switch (currentMode) {
    case PULSE:
      for(int i = 0; i < 10; i++) {
        sendManch(true);
      }
      tx_flush();
      break;
      
    case PLOT:
      if(readBit()) {
        delayMicrosecondsDebug(T_US*10);
      }
      break;
      
    case EXCHANGE:
      if (readBit()) {
        String rcv;
        if (recvString(rcv)) {
          Serial.print("Received: ");
          Serial.println(rcv);
          displayMessage(rcv);
        }
      }
      break;
      
    case CAPACITY_RX:
      if (readBit()) {
        // Serial.println("Starting bit reception:");
        size_t bitsReceived = 0;
        while (bitsReceived < 250) {  // Receive exactly 250 bits
          bool bit = recvManch();
          Serial.print(bit ? "1" : "0");
          bitsReceived++;
        }
        // Serial.println("\nReception complete");
      }
      break;
      
    case CAPACITY_TX:
      break;
  }

}

void delayMicrosecondsDebug(unsigned long us) {
  Serial.println("delayMicrosecondsDebug: " + String(us));
  std::vector<std::pair<unsigned long, float>> data;
  unsigned long start = micros();
  while(true) {
    unsigned long now = micros();
    unsigned long diff = now - start;
    // Serial.println("diff: " + String(diff));
    if (diff > us) {
      start = now; 
      break;
    }
    data.push_back({diff, analogRead(RX_PIN)*5.0f/1024.0f});
    float d = T_US/20.;
    if (d > 1000) {
      delay(d/1000.0f);
    } else {  
      delayMicroseconds(d);
    }
  }
  for (auto &p : data) {
    Serial.println("t=" + String(p.first) + " | " + String(p.second));
  }
}

void displayMessage(const String &msg) {
  matrix.beginDraw();

  matrix.stroke(0xFFFFFFFF);
  matrix.textScrollSpeed(50);

  // add the text
  matrix.textFont(Font_5x7);
  matrix.beginText(0, 1, 0xFFFFFF);
  matrix.println(msg.c_str());
  matrix.endText(SCROLL_LEFT);

  matrix.endDraw();
}

void tx_flush() {
  Serial.print("tx flush: ");
  for (size_t i = 0; i < tx_buffer_idx; i++) {
    Serial.print(tx_buffer[i] ? "1" : "0");
  }
  Serial.println();
  for (size_t i = 0; i < tx_buffer_idx; i++) {
    digitalWrite(LASER_TTL_PIN, tx_buffer[i] ? HIGH : LOW);
    delayMicroseconds(T_US/2);
  }
  tx_buffer.reset();
  tx_buffer_idx = 0;

  digitalWrite(LASER_TTL_PIN, LOW); // TODO: maybe this is a bad idea
}

void sendBit(bool bit) {
  assert(tx_buffer_idx < TX_BUFFER_SIZE);
  tx_buffer[tx_buffer_idx++] = bit;
}

bool readBit() {
  // int v = analogRead(RX_PIN);
  // return v > rx_thresh;
  return digitalRead(RX_PIN);
}

void sendManch(bool bit) {
  // Serial.println("sm" + String(bit));
  sendBit(bit);
  sendBit(!bit);
}

bool recvManch() {
  bool prev = readBit();
  while (true) {
    bool curr = readBit();
    if (curr != prev) {
      // prev = curr;
      break;
    }
  }
  
  // sample in the middle
  // delayMicroseconds(T_US/4);
  // bool mid = !readBit();
  // delayMicroseconds(T_US/2);

  // Serial.println("rm" + String(mid));

  // return mid;

  delayMicroseconds(T_US*0.75);
  return prev;
}


void sendPacket(const std::byte *data, size_t len) {
  Serial.print("tx packet (");
  Serial.print(len);
  Serial.println(" bytes)");

  // preamble = clock + start
  for (int i = PREAMBLE_LEN - 1; i >= 0; i--) {
    bool bit = (PREAMBLE_PATTERN >> i) & 0x1;
    sendManch(bit);
  }
  sendManch(0); // separator

  // header = length (one byte)
  uint8_t L = static_cast<uint8_t>(len);
  for (int i = 7; i >= 0; i--) {
    sendManch((L >> i) & 0x1);
  }
  // payload bits
  for (size_t b = 0; b < len; b++) {
    uint8_t v = std::to_integer<uint8_t>(data[b]);
    for (int i = 7; i >= 0; i--) {
      sendManch((v >> i) & 0x1);
    }
  }
  sendBit(0);
  tx_flush();
  Serial.println("tx done");
}

bool recvPacket(std::byte *payload, size_t &length) {
  // Serial.println("rx: packet");
  // clear buffer
  for (size_t i = 0; i < length; i++) payload[i] = std::byte{0};


  // Serial.println("rx: clock sync");
  // clock sync
  int matched = 0;
  bool syncd = false;
  bool last = false;
  while (true) {
    bool bit = recvManch();
    
    if (bit != last) {
      matched++;
    } else {
      if(syncd) {
        // Serial.println("rx: clock end?");
        if(bit){
          Serial.println("rx [failure] - init header was (1) not 0");
          return false;
        }

        break;
      } else {
        matched = 0;
      }
    }

    if (matched == PREAMBLE_LEN / 2) {
      // Serial.println("rx: matched");
      syncd = true;
    }

    last = bit;
  }

  // Serial.println("rx: header");
  // header
  uint8_t L = 0;
  for (int i = 7; i >= 0; i--) {
    if (recvManch()) L |= (1 << i);
  }
  if (L > length) {
    Serial.println("rx [too long]");
    return false;
  }

  // payload bits
  for (uint16_t i = 0; i < uint16_t(L) * 8; i++) {
    bool bit = recvManch();
    size_t byteIdx = i / 8;
    int    bitPos  = 7 - (i % 8);
    if (bit) {
      payload[byteIdx] |= std::byte{uint8_t(1u << bitPos)};
    } else {
      payload[byteIdx] &= std::byte{uint8_t(~(1u << bitPos))};
    }
  }
  length = L;

  Serial.println("rx: done");
  return true;
}

void sendString(const String &msg) {
  size_t len = msg.length();
  auto  buf = std::make_unique<std::byte[]>(len);
  for (size_t i = 0; i < len; i++) {
    buf[i] = std::byte{ static_cast<uint8_t>(msg.charAt(i)) };
  }
  sendPacket(buf.get(), len);
}

bool recvString(String &msg) {
  std::byte buf[32];
  size_t   len = sizeof(buf);
  if (!recvPacket(buf, len)) return false;
  msg = "";
  for (size_t i = 0; i < len; i++) {
    msg += char(std::to_integer<uint8_t>(buf[i]));
  }
  return true;
}

String readSerial() {
  if (Serial.available() > 0) {
    String incoming = Serial.readStringUntil('\n');
    incoming.trim();
    return incoming;
  }
  return "";
}
