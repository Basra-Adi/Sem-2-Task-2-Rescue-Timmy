#include <Wire.h>     // I2C Library
#include <SPI.h>      // SPI library
#include <MFRC522.h>  // RFID reader library

//MPU6050
const int MPU = 0x68; 
float GyroZ, accGyroZ, GyroErrorZ;
float elapsedTime, currentTime, previousTime;
float yaw;
int c = 0;

//RFID
const int SS_PIN = 10;
const int RST_PIN = 9;
MFRC522 mfrc522(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;
int block=2;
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
}

void loop() {
  yaw_calculate();
  // Look for new cards
  if (!mfrc522.PICC_IsNewCardPresent()) {
    return;
  }

  // Select one of the cards
  if (!mfrc522.PICC_ReadCardSerial()) {
    return;
  }
  Serial.println(yaw);
}

void yaw_calculate() {
  if(millis() < 1000){
    calculate_IMU_error();  
  }

  previousTime = currentTime;
  currentTime = millis();
  elapsedTime = (currentTime - previousTime)/1000; //elapsed time in seconds
  
  Wire.beginTransmission(MPU);
  Wire.write(0x47); //communicates to the GyroZ register
  Wire.endTransmission(false);
  Wire.requestFrom(MPU, 6, true); 
  GyroZ = (Wire.read() << 8 | Wire.read()) / 131.0; 

  GyroZ = (GyroZ*0.8 + accGyroZ*0.2) - GyroErrorZ; 
  
  if (1.3 > abs(GyroZ)) {
    GyroZ = 0;
  }

  accGyroZ = (GyroZ * 0.6) + (accGyroZ * 0.4);  

  yaw = yaw + GyroZ * elapsedTime;
}

void calculate_IMU_error() {  
  while (c < 1000) { //read 1000 values
    Wire.beginTransmission(MPU);
    Wire.write(0x47); 
    Wire.endTransmission(false);
    Wire.requestFrom(MPU, 6, true); 
    GyroZ = (Wire.read() << 8 | Wire.read()) / 131.0;
    GyroErrorZ = GyroZ + GyroErrorZ; //total sum
    c++;
  }
  //avg drift
  GyroErrorZ = GyroErrorZ / 1000;
}


