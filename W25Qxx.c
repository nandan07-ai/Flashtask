/*
 * W25Qxx.c
 *
 *  Created on: Apr 9, 2026
 *      Author: Tarun Kumar M
 */

#include "main.h"
#include "W25Qxx.h"

extern SPI_HandleTypeDef hspi1;

#define CS_LOW()  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_RESET)
#define CS_HIGH() HAL_GPIO_WritePin(GPIOB, GPIO_PIN_0, GPIO_PIN_SET)
#define numBlock 32
#define W25Q_SPI hspi1

void spi_write(uint8_t *data,uint8_t len){
	HAL_SPI_Transmit(&hspi1, data, len, 2000);
}

void spi_read(uint8_t *data,uint8_t len){
	HAL_SPI_Receive(&hspi1, data, len, 5000);
}
void W25Q_reset(void){
	uint8_t tdata[2];
	tdata[0] = 0x66; //enable reset
	tdata[1] = 0x99;//reset
	CS_LOW();
	HAL_SPI_Transmit(&hspi1, tdata, 2, 1000);
	CS_HIGH();
	HAL_Delay(100);
}

uint32_t read_ID(void){
	uint8_t data = 0x9F;
	uint8_t rData[3];
	CS_LOW();
	HAL_SPI_Transmit(&hspi1, &data, 1, 1000);
	HAL_SPI_Receive(&hspi1, rData, 3, 3000);
	CS_HIGH();
	return((rData[0]<<16)|(rData[1]<<8)|rData[2]);
}

void write_enable(void){
	uint8_t data = 0x06;
	CS_LOW();
	spi_write(&data,1);
	CS_HIGH();
	HAL_Delay(100);
}
void write_disable(void){
	uint8_t data = 0x04;
	CS_LOW();
	spi_write(&data,1);
	CS_HIGH();
	HAL_Delay(100);
}

uint8_t W25Q_Read_Status(void)
{
    uint8_t cmd = 0x05;
    uint8_t status;

    CS_LOW();
    spi_write(&cmd, 1);
    spi_read(&status, 1);
    CS_HIGH();

    return status;
}


void erase_sector(uint16_t numsector){
	write_enable();
	uint8_t tdata[6];
	uint32_t memaddr = numsector*16*256;

	write_enable();
	if(numsector>512){// 3 byte flash this is what we are using
		tdata[0] = 0x20;
		tdata[1] = (memaddr>>16)&0xFF;
		tdata[2] = (memaddr>>8)&0xFF;
		tdata[3] = (memaddr)&0xFF;
		CS_LOW();
		spi_write(tdata, 4);
		CS_HIGH();
	}
	else{//4byte flash
		tdata[0] = 0x20;
		tdata[1] = (memaddr>>16)&0xFF;//framing the command followed by the address
		tdata[2] = (memaddr>>8)&0xFF;
		tdata[3] = (memaddr)&0xFF;
		CS_LOW();
		spi_write(tdata, 5);
		CS_HIGH();
	}
	HAL_Delay(450);//time required for the sector erase to occur
	write_disable();
}

uint32_t bytestowrite (uint32_t size, uint16_t offset)//ensure you dont cross a page boundary 256bytes
		{
			if ((size+offset)<256)
				return size;
			else
				return 256-offset;
		}

void W25Q_Write_Page (uint32_t page, uint16_t offset, uint32_t size, uint8_t *data)
{
	uint8_t tData[266];//buffer
	uint32_t startPage = page;
	uint32_t endPage  = startPage + ((size+offset-1)/256);
	uint32_t numPages = endPage-startPage+1;
	uint16_t startSector  = startPage/16;
	uint16_t endSector  = endPage/16;
	uint16_t numSectors = endSector-startSector+1;
	for (uint16_t i=0; i<numSectors; i++)
	{
		erase_sector(startSector++);//erase all the sectors which are being used
	}

	while (W25Q_Read_Status() & 0x01);// wait till sector erase is being done
	uint32_t dataPosition = 0;

	// write the data
	for (uint32_t i=0; i<numPages; i++)
	{
		uint32_t memAddr = (startPage*256)+offset;
		uint16_t bytesremaining  = bytestowrite(size, offset);

		write_enable();
                uint32_t indx = 0;
		if (numBlock<512)   // Chip Size<256Mb 3 byte addressing
		{
			tData[0] = 0x02;  // page program command
			tData[1] = (memAddr>>16)&0xFF;  // MSB of the memory Address
			tData[2] = (memAddr>>8)&0xFF;
			tData[3] = (memAddr)&0xFF; // LSB of the memory Address

			indx = 4;
		}
		else//4 byte addrsssig
		{
			tData[0] = 0x12;  // page program with 4-Byte Address
			tData[1] = (memAddr>>24)&0xFF;  // MSB of the memory Address
			tData[2] = (memAddr>>16)&0xFF;
			tData[3] = (memAddr>>8)&0xFF;
			tData[4] = (memAddr)&0xFF; // LSB of the memory Address

			indx = 5;
		}
		uint16_t bytestosend  = bytesremaining + indx;//spi tranfer size

		for (uint16_t i=0; i<bytesremaining; i++)
		{
			tData[indx++] = data[i+dataPosition];
		}
		CS_LOW();
		spi_write(tData, bytestosend);
		CS_HIGH();
		startPage++;
		offset = 0;
		size = size-bytesremaining;
		dataPosition = dataPosition+bytesremaining;
		while (W25Q_Read_Status() & 0x01);  // wait until done


	}
}
void W25Q_Read (uint32_t startPage, uint8_t offset, uint32_t size, uint8_t *rData)
{
	uint8_t tData[5];
	uint32_t memAddr = (startPage*256) + offset;

	if (numBlock<512)   // Chip Size<256Mb
	{
		tData[0] = 0x03;  // enable Read
		tData[1] = (memAddr>>16)&0xFF;  // MSB of the memory Address
		tData[2] = (memAddr>>8)&0xFF;
		tData[3] = (memAddr)&0xFF; // LSB of the memory Address
	}
	else
	{
		tData[0] = 0x13;  // Read Data with 4-Byte Address
		tData[1] = (memAddr>>24)&0xFF;  // MSB of the memory Address
		tData[2] = (memAddr>>16)&0xFF;
		tData[3] = (memAddr>>8)&0xFF;
		tData[4] = (memAddr)&0xFF; // LSB of the memory Address
	}
	CS_LOW();  // pull the CS Low
	  // pull the CS Low
	if (numBlock<512)
	{
		spi_write(tData, 4);  // send read instruction along with the 24 bit memory address
	}
	else
	{
		spi_write(tData, 5);  // send read instruction along with the 32 bit memory address
	}
	spi_read(rData, size);  // Read the data
	CS_HIGH();
}

void W25Q_Read2(uint32_t startPage, uint8_t offset, uint32_t size, uint8_t *rData)
{
    uint8_t tData[4];
    uint32_t memAddr = (startPage*256) + offset;

    tData[0] = 0x03;
    tData[1] = (memAddr >> 16) & 0xFF;
    tData[2] = (memAddr >> 8) & 0xFF;
    tData[3] = memAddr & 0xFF;

    CS_LOW();

    HAL_SPI_Transmit(&hspi1, tData, 4, 1000);

    // ⚠️ IMPORTANT: use TransmitReceive
    for (uint32_t i = 0; i < size; i++)
    {
        uint8_t dummy = 0xFF;
        HAL_SPI_TransmitReceive(&hspi1, &dummy, &rData[i], 1, 1000);
    }

    CS_HIGH();
}
void W25Q_FastRead (uint32_t startPage, uint8_t offset, uint32_t size, uint8_t *rData)
{
	uint8_t tData[6];
	uint32_t memAddr = (startPage*256) + offset;

	if (numBlock<512)   // Chip Size<256Mb
	{
		tData[0] = 0x0B;  // enable Fast Read
		tData[1] = (memAddr>>16)&0xFF;  // MSB of the memory Address
		tData[2] = (memAddr>>8)&0xFF;
		tData[3] = (memAddr)&0xFF; // LSB of the memory Address
		tData[4] = 0;  // Dummy clock
	}
	else
	{
		tData[0] = 0x0C;  // Fast Read with 4-Byte Address
		tData[1] = (memAddr>>24)&0xFF;  // MSB of the memory Address
		tData[2] = (memAddr>>16)&0xFF;
		tData[3] = (memAddr>>8)&0xFF;
		tData[4] = (memAddr)&0xFF; // LSB of the memory Address
		tData[5] = 0;  // Dummy clock
	}

	CS_LOW();  // pull the CS Low
	if (numBlock<512)
	{
		spi_write(tData, 5);  // send read instruction along with the 24 bit memory address
	}
	else
	{
		spi_write(tData, 6);  // send read instruction along with the 32 bit memory address
	}

	spi_read(rData, size);  // Read the data
	CS_HIGH();  // pull the CS High
}

void W25Q_ChipErase(void)
{
    uint8_t cmd;

    write_enable();   // Step 1: Enable write

    cmd = 0xC7;       // Chip Erase command (or 0x60)

    CS_LOW();          // Step 2: Select chip
    spi_write(&cmd, 1);  // Step 3: Send only command (NO ADDRESS)
    CS_HIGH();         // Step 4: Deselect → erase starts

    // Step 5: Wait until erase completes (IMPORTANT)
   // while (W25Q_Read_Status() & 0x01);  // WIP bit
    HAL_Delay(30000);
    write_disable();  // Optional (WEL auto clears anyway)
}
void W25Q_Write_Byte(uint32_t addr, uint8_t data)
{
    uint8_t tData[5];

    write_enable();

    tData[0] = 0x02; // Page program
    tData[1] = (addr >> 16) & 0xFF;
    tData[2] = (addr >> 8) & 0xFF;
    tData[3] = addr & 0xFF;
    tData[4] = data;

    CS_LOW();
    spi_write(tData, 5);
    CS_HIGH();

    while (W25Q_Read_Status() & 0x01); // wait till done
}









