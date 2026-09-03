#include <Wire.h>     // I2C Library
#include <SPI.h>      // SPI library
#include <MFRC522.h>  // RFID reader library
#include <QTRSensors.h> // QTR Sensor Library

QTRSensors qtr;

const uint8_t SensorCount = 4;
uint16_t sensorValues[SensorCount];

//MPU6050
const int MPU = 0x68; 
float GyroZ, accGyroZ, GyroErrorZ;
float elapsedTime_G, currentTime_G, previousTime_G;
unsigned long previousTime_Q;
float yaw, yaw_test;
int c = 0;

//RFID
const int SS_PIN = 10;
const int RST_PIN = 9;
MFRC522 mfrc522(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;
int block = 2;
byte blockcontent[16] = {"Last-Minute-Engg"};
byte readbackblock[18];

//Write specific block
int writeBlock(int blockNumber, byte arrayAddress[]) {
  //this makes sure that we only write into data blocks. Every 4th block is a trailer block for the access/security info.
  int largestModulo4Number = blockNumber / 4 * 4;
  int trailerBlock = largestModulo4Number + 3;  //determine trailer block for the sector
  if (blockNumber > 2 && (blockNumber + 1) % 4 == 0) {
    Serial.print(blockNumber);
    Serial.println(" is a trailer block:");
    return 2;
  }
  Serial.print(blockNumber);
  Serial.println(" is a data block:");

  //authentication of the desired block for access
  byte status = mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, trailerBlock, &key, &(mfrc522.uid));
  if (status != MFRC522::STATUS_OK) {
    Serial.print("PCD_Authenticate() failed: ");
    Serial.println(mfrc522.GetStatusCodeName(status));
    return 3;  //return "3" as error message
  }

  //writing the block
  status = mfrc522.MIFARE_Write(blockNumber, arrayAddress, 16);
  //status = mfrc522.MIFARE_Write(9, value1Block, 16);
  if (status != MFRC522::STATUS_OK) {
    Serial.print("MIFARE_Write() failed: ");
    Serial.println(mfrc522.GetStatusCodeName(status));
    return 4;  //return "4" as error message
  }
  Serial.println("block was written");
}

//Read specific block
int readBlock(int blockNumber, byte arrayAddress[]) {
  int largestModulo4Number = blockNumber / 4 * 4;
  int trailerBlock = largestModulo4Number + 3;  //determine trailer block for the sector

  //authentication of the desired block for access
  byte status = mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, trailerBlock, &key, &(mfrc522.uid));

  if (status != MFRC522::STATUS_OK) {
    Serial.print("PCD_Authenticate() failed (read): ");
    Serial.println(mfrc522.GetStatusCodeName(status));
    return 3;  //return "3" as error message
  }

  //reading a block
  byte buffersize = 18;                                                  //we need to define a variable with the read buffer size, since the MIFARE_Read method below needs a pointer to the variable that contains the size...
  status = mfrc522.MIFARE_Read(blockNumber, arrayAddress, &buffersize);  //&buffersize is a pointer to the buffersize variable; MIFARE_Read requires a pointer instead of just a number
  if (status != MFRC522::STATUS_OK) {
    Serial.print("MIFARE_read() failed: ");
    Serial.println(mfrc522.GetStatusCodeName(status));
    return 4;  //return "4" as error message
  }
  Serial.println("block was read");
}

//Left Motor
const int In1 = 7;
const int In2 = 8;
const int EnA = 6;

//Right Motor
const int In3 = 2;
const int In4 = 4;
const int EnB = 5;

unsigned long motor_delay;
unsigned long pm_time;

int delay_motor;

//Ultrasonic Sensor
const int trigPin = 3;
const int echoPin = 1;


void setup() {
  Serial.begin(9600);

  Wire.begin();                      // init comunication
  Wire.beginTransmission(MPU);       // Start communication with MPU6050 // MPU=0x68
  Wire.write(0x6B);                  // Talk to the register 6B
  Wire.write(0x00);                  // Make reset - place a 0 into the 6B register
  Wire.endTransmission(true);        // end the transmission  

  SPI.begin();
  mfrc522.PCD_Init(); 
  for (byte i = 0; i < 6; i++) {
   key.keyByte[i] = 0xFF; 
  }

  qtr.setTypeAnalog();
  qtr.setSensorPins((const uint8_t[]){A0, A1, A2, A3}, SensorCount);

  for (uint16_t i = 0; i < 400; i++) {
    qtr.calibrate();
  }

  //Motor Left
  pinMode(In1, OUTPUT);
  pinMode(In2, OUTPUT);
  pinMode(EnA, OUTPUT);

  //Motor Right
  pinMode(In3, OUTPUT);
  pinMode(In4, OUTPUT);
  pinMode(EnB, OUTPUT);
}

void loop() {
  yaw_calculate();
  speed_control();
  line_sensor();
  analogArray();

  // Look for new cards
  if (!mfrc522.PICC_IsNewCardPresent()) {
    return;
  }
  // Select one of the cards
  if (!mfrc522.PICC_ReadCardSerial()) {
    return;
  }
  Serial.println("card selected");

  //the blockcontent array is written into the card block
  writeBlock(block, blockcontent);

  //read the block back
  readBlock(block, readbackblock);

  //print the block contents
  Serial.print("read block: ");
  for (int j = 0; j < 16; j++) {
    Serial.write(readbackblock[j]);
  }
  Serial.println("");
}

void speed_control(){
  analogWrite(EnA, 0);
  analogWrite(EnB, 0);
  while(yaw > 5){
    if(millis() - motor_delay > 10){
      motor_delay = millis();
      yaw_calculate();
      motor_right();
    }
    if (yaw < 2){
      break;
    }
  }
  while(yaw < -5){
    if(millis() - motor_delay > 10){
      motor_delay = millis();
      yaw_calculate();
      motor_left();
    }
    if (yaw > -2){
      break;
    }
  }
  while(2 >= yaw >= -2){
    yaw_calculate();
    motor_straight();
    if (yaw < -5 || yaw > 5){
      break;
    }
  }
}

void yaw_calculate() {
  if(c == 1){
    calculate_IMU_error();  
  }

  Serial.print(" ");
  Serial.print(yaw_test);
  Serial.print(" ");
  //Serial.print(AccelY);
  Serial.print(yaw);
  Serial.print(" ");

  previousTime_G = currentTime_G;
  currentTime_G = millis();
  elapsedTime_G = (currentTime_G - previousTime_G)/1000; //elapsed time in seconds
  
  Wire.beginTransmission(MPU);
  Wire.write(0x47); //communicates to the GyroZ register
  Wire.endTransmission(false);
  Wire.requestFrom(MPU, 6, true); 
  GyroZ = (Wire.read() << 8 | Wire.read()) / 131.0; 
  Serial.println(GyroZ);

  GyroZ = (GyroZ*0.8 + accGyroZ*0.2) - GyroErrorZ; 
  if (1.3 > abs(GyroZ)) {
    GyroZ = 0;
  }
  accGyroZ = (GyroZ * 0.6) + (accGyroZ * 0.4);  

  yaw_test = GyroZ * elapsedTime_G;

  yaw = yaw + GyroZ * elapsedTime_G;

  if (abs(yaw) < 0.065){
    yaw = 0;
  }
}

void calculate_IMU_error() {  
  while (c < 3000) { //read 1000 values
    Wire.beginTransmission(MPU);
    Wire.write(0x47); 
    Wire.endTransmission(false);
    Wire.requestFrom(MPU, 6, true); 
    GyroZ = (Wire.read() << 8 | Wire.read()) / 131.0;
    GyroErrorZ = GyroZ + GyroErrorZ; //total sum
    c++;
  }
  //avg drift
  GyroErrorZ = GyroErrorZ / 3000;
  c = 0;
}

void line_sensor() {
  if(millis() - previousTime_Q > 1) {
    previousTime_Q = millis();
    qtr.read(sensorValues);
  }
}

void analogArray(){
  // read calibrated sensor values and obtain a measure of the line position
  // from 0 to 5000 (for a white line, use readLineWhite() instead)
  uint16_t position = qtr.readLineBlack(sensorValues);
  // print the sensor values as numbers from 0 to 1000, where 0 means maximum
  // reflectance and 1000 means minimum reflectance, followed by the line
  // position
  Serial.print("Analog: ");
  for (uint8_t i = 0; i < SensorCount; i++)
  {
    Serial.print(sensorValues[i]);
    Serial.print('\t');
  }
  Serial.println(position);
}

void motor_straight() {
  if(millis() - pm_time > 100){
    pm_time = millis();
    analogWrite(EnA, 150);
    analogWrite(EnB, 150);

    digitalWrite(In1, HIGH);
    digitalWrite(In2, LOW);
    digitalWrite(In3, HIGH);
    digitalWrite(In4, LOW);
  }

  if(millis() - pm_time > 200){
    pm_time = millis();
    digitalWrite(In1, LOW);
    digitalWrite(In2, LOW);
    digitalWrite(In3, LOW);
    digitalWrite(In4, LOW);
  }
}

void motor_left() {
  if(millis() - pm_time > 10){
    pm_time = millis();
    analogWrite(EnA, 150);
    analogWrite(EnB, 185);

    digitalWrite(In1, HIGH);
    digitalWrite(In2, LOW);
    digitalWrite(In3, HIGH);
    digitalWrite(In4, LOW);
  }

  if(millis() - pm_time > 10){
    pm_time = millis();
    digitalWrite(In1, LOW);
    digitalWrite(In2, LOW);
    digitalWrite(In3, LOW);
    digitalWrite(In4, LOW);
  }
}

void motor_right() {
  if(millis() - pm_time > 10){
    pm_time = millis();
    analogWrite(EnA, 255);
    analogWrite(EnB, 140);

    digitalWrite(In1, HIGH);
    digitalWrite(In2, LOW);
    digitalWrite(In3, HIGH);
    digitalWrite(In4, LOW);
  }

  if(millis() - pm_time > 10){
    pm_time = millis();
    digitalWrite(In1, LOW);
    digitalWrite(In2, LOW);
    digitalWrite(In3, LOW);
    digitalWrite(In4, LOW);
  }
}

void motor_test() {
  if(millis() - pm_time > 100){
    pm_time = millis();
    analogWrite(EnB, 200);
    analogWrite(EnA, 200);

    digitalWrite(In1, HIGH);
    digitalWrite(In2, LOW);
    digitalWrite(In3, HIGH);
    digitalWrite(In4, LOW);
  }

  if(millis() - pm_time > 200){
    pm_time = millis();
    digitalWrite(In1, LOW);
    digitalWrite(In2, LOW);
    digitalWrite(In3, LOW);
    digitalWrite(In4, LOW);
  }
}


