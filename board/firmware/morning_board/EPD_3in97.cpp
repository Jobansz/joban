/*****************************************************************************
* | File      	:   EPD_3IN97.c
* | Author      :   Waveshare team
* | Function    :   1.54inch e-paper V2
* | Info        :
*----------------
* |	This version:   V1.0
* | Date        :   2019-06-11
* | Info        :
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documnetation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to  whom the Software is
# furished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in
# all copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS OR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
# THE SOFTWARE.
#
******************************************************************************/
#include "EPD_3in97.h"
volatile int EPD_busyTimeouts = 0;
#include "Debug.h"
#include <time.h> 

/******************************************************************************
function :	Software reset
parameter:
******************************************************************************/
static void EPD_3IN97_Reset(void)
{
    DEV_Digital_Write(EPD_RST_PIN, 1);
    DEV_Delay_ms(20);
    DEV_Digital_Write(EPD_RST_PIN, 0);
    DEV_Delay_ms(2);
    DEV_Digital_Write(EPD_RST_PIN, 1);
    DEV_Delay_ms(20);
}

/******************************************************************************
function :	send command
parameter:
     Reg : Command register
******************************************************************************/
static void EPD_3IN97_SendCommand(UBYTE Reg)
{
    DEV_Digital_Write(EPD_DC_PIN, 0);
    DEV_Digital_Write(EPD_CS_PIN, 0);
    DEV_SPI_WriteByte(Reg);
    DEV_Digital_Write(EPD_CS_PIN, 1);
}

/******************************************************************************
function :	send data
parameter:
    Data : Write data
******************************************************************************/
static void EPD_3IN97_SendData(UBYTE Data)
{
    DEV_Digital_Write(EPD_DC_PIN, 1);
    DEV_Digital_Write(EPD_CS_PIN, 0);
    DEV_SPI_WriteByte(Data);
    DEV_Digital_Write(EPD_CS_PIN, 1);
}

/******************************************************************************
function :	Wait until the busy_pin goes LOW
parameter:
******************************************************************************/
static void EPD_3IN97_ReadBusy(void)
{
    Debug("e-Paper busy\r\n");
    DEV_Delay_ms(100);
    // never wait forever: a refresh takes a few seconds at most, so give up after 10 and let the board carry on
    unsigned long t0 = millis();
    while(DEV_Digital_Read(EPD_BUSY_PIN) == 1) {      //LOW: idle, HIGH: busy
        if (millis() - t0 > 10000) { EPD_busyTimeouts++; break; }
        DEV_Delay_ms(10);
    }
    Debug("e-Paper busy release\r\n");
}

/******************************************************************************
function :	Turn On Display full
parameter:
******************************************************************************/
static void EPD_3IN97_TurnOnDisplay(void)
{
    EPD_3IN97_SendCommand(0x22);
    EPD_3IN97_SendData(0xF7);
	EPD_3IN97_SendCommand(0x20);
    EPD_3IN97_ReadBusy();
}

static void EPD_3IN97_TurnOnDisplay_Fast(void)
{
    EPD_3IN97_SendCommand(0x22);
    EPD_3IN97_SendData(0xD7);
	EPD_3IN97_SendCommand(0x20);
    EPD_3IN97_ReadBusy();
}

static void EPD_3IN97_TurnOnDisplay_4GRAY(void)
{
    EPD_3IN97_SendCommand(0x22);
    EPD_3IN97_SendData(0xD7);
	EPD_3IN97_SendCommand(0x20);
    EPD_3IN97_ReadBusy();
}

static void EPD_3IN97_TurnOnDisplay_Part(void)
{
    EPD_3IN97_SendCommand(0x22);
    EPD_3IN97_SendData(0xFF);
    EPD_3IN97_SendCommand(0x20);
    EPD_3IN97_ReadBusy();
}

/******************************************************************************
function :	Initialize the e-Paper register
parameter:
******************************************************************************/
void EPD_3IN97_Init(void)
{
    EPD_3IN97_Reset();

    EPD_3IN97_ReadBusy();
    EPD_3IN97_SendCommand(0x12);  //SWRESET
    EPD_3IN97_ReadBusy();

    EPD_3IN97_SendCommand(0x18);
    EPD_3IN97_SendData(0x80);

    EPD_3IN97_SendCommand(0x0C);
	EPD_3IN97_SendData(0xAE);
	EPD_3IN97_SendData(0xC7);
	EPD_3IN97_SendData(0xC3);
	EPD_3IN97_SendData(0xC0);
	EPD_3IN97_SendData(0x80);

    EPD_3IN97_SendCommand(0x01); //Driver output control
    EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)%256);
    EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)/256);
    EPD_3IN97_SendData(0x02);

    EPD_3IN97_SendCommand(0x3C); //BorderWavefrom
    EPD_3IN97_SendData(0x01);

    EPD_3IN97_SendCommand(0x11); //data entry mode       
	EPD_3IN97_SendData(0x01);

	EPD_3IN97_SendCommand(0x44); //set Ram-X address start/end position   
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData((EPD_3IN97_WIDTH-1)%256);    
	EPD_3IN97_SendData((EPD_3IN97_WIDTH-1)/256);

	EPD_3IN97_SendCommand(0x45); //set Ram-Y address start/end position    
    EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)%256);    
	EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)/256);  
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);

    EPD_3IN97_SendCommand(0x4E);   // set RAM x address count to 0;
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendCommand(0x4F);   // set RAM y address count to 0X199;    
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);
    EPD_3IN97_ReadBusy();

}
//Fast update initialization
void EPD_3IN97_Init_Fast(void)
{
	EPD_3IN97_Reset(); 
	
	EPD_3IN97_ReadBusy();   
	EPD_3IN97_SendCommand(0x12);  //SWRESET
	EPD_3IN97_ReadBusy();   
	
	EPD_3IN97_SendCommand(0x0C);
	EPD_3IN97_SendData(0xAE);
	EPD_3IN97_SendData(0xC7);
	EPD_3IN97_SendData(0xC3);
	EPD_3IN97_SendData(0xC0);
	EPD_3IN97_SendData(0x80);
	
	EPD_3IN97_SendCommand(0x01); //Driver output control      
	EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)%256);   
	EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)/256);
	EPD_3IN97_SendData(0x02);

	EPD_3IN97_SendCommand(0x11); //data entry mode       
	EPD_3IN97_SendData(0x01);

	EPD_3IN97_SendCommand(0x44); //set Ram-X address start/end position   
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData((EPD_3IN97_WIDTH-1)%256);    
	EPD_3IN97_SendData((EPD_3IN97_WIDTH-1)/256);

	EPD_3IN97_SendCommand(0x45); //set Ram-Y address start/end position    
    EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)%256);    
	EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)/256);  
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);


	EPD_3IN97_SendCommand(0x4E);   // set RAM x address count to 0;
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendCommand(0x4F);   // set RAM y address count to 0X199;    
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);
    EPD_3IN97_ReadBusy();

	EPD_3IN97_SendCommand(0x3C); //BorderWavefrom
	EPD_3IN97_SendData(0x01);	
	
	EPD_3IN97_SendCommand(0x18);   
	EPD_3IN97_SendData(0x80); 
	//Fast(1.5s)
	EPD_3IN97_SendCommand(0x1A); 
	EPD_3IN97_SendData(0x6A);

}
//4 Gray update initialization
void EPD_3IN97_Init_4GRAY(void)
{
	EPD_3IN97_Reset();
	
	EPD_3IN97_ReadBusy();   
	EPD_3IN97_SendCommand(0x12);  //SWRESET
	EPD_3IN97_ReadBusy();   
	
	EPD_3IN97_SendCommand(0x0C);
	EPD_3IN97_SendData(0xAE);
	EPD_3IN97_SendData(0xC7);
	EPD_3IN97_SendData(0xC3);
	EPD_3IN97_SendData(0xC0);
	EPD_3IN97_SendData(0x80);
	
	EPD_3IN97_SendCommand(0x01); //Driver output control      
	EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)%256);   
	EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)/256);
	EPD_3IN97_SendData(0x02);

	EPD_3IN97_SendCommand(0x11); //data entry mode       
	EPD_3IN97_SendData(0x01);

	EPD_3IN97_SendCommand(0x44); //set Ram-X address start/end position   
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData((EPD_3IN97_WIDTH-1)%256);    
	EPD_3IN97_SendData((EPD_3IN97_WIDTH-1)/256);

	EPD_3IN97_SendCommand(0x45); //set Ram-Y address start/end position    
    EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)%256);    
	EPD_3IN97_SendData((EPD_3IN97_HEIGHT-1)/256);  
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);


	EPD_3IN97_SendCommand(0x4E);   // set RAM x address count to 0;
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendCommand(0x4F);   // set RAM y address count to 0X199;    
	EPD_3IN97_SendData(0x00);
	EPD_3IN97_SendData(0x00);
    EPD_3IN97_ReadBusy();

	EPD_3IN97_SendCommand(0x3C); //BorderWavefrom
	EPD_3IN97_SendData(0x01);	
	
	EPD_3IN97_SendCommand(0x18);   
	EPD_3IN97_SendData(0x80); 
	//4 Gray
	EPD_3IN97_SendCommand(0x1A); 
	EPD_3IN97_SendData(0x5A);

}
/******************************************************************************
function :	Clear screen
parameter:
******************************************************************************/
void EPD_3IN97_Clear(void)
{
    UWORD Width, Height;
    Width = (EPD_3IN97_WIDTH % 8 == 0)? (EPD_3IN97_WIDTH / 8 ): (EPD_3IN97_WIDTH / 8 + 1);
    Height = EPD_3IN97_HEIGHT;

    EPD_3IN97_SendCommand(0x24);
    for (UWORD j = 0; j < Height; j++) {
        for (UWORD i = 0; i < Width; i++) {
            EPD_3IN97_SendData(0XFF);
        }
        DEV_Delay_ms(1);
    }
    EPD_3IN97_SendCommand(0x26);
    for (UWORD j = 0; j < Height; j++) {
        for (UWORD i = 0; i < Width; i++) {
            EPD_3IN97_SendData(0XFF);
        }
        DEV_Delay_ms(1);
    }
    EPD_3IN97_TurnOnDisplay();
}

void EPD_3IN97_Clear_Black(void)
{
    UWORD Width, Height;
    Width = (EPD_3IN97_WIDTH % 8 == 0)? (EPD_3IN97_WIDTH / 8 ): (EPD_3IN97_WIDTH / 8 + 1);
    Height = EPD_3IN97_HEIGHT;

    EPD_3IN97_SendCommand(0x24);
    for (UWORD j = 0; j < Height; j++) {
        for (UWORD i = 0; i < Width; i++) {
            EPD_3IN97_SendData(0X00);
        }
        DEV_Delay_ms(1);
    }
    EPD_3IN97_SendCommand(0x26);
    for (UWORD j = 0; j < Height; j++) {
        for (UWORD i = 0; i < Width; i++) {
            EPD_3IN97_SendData(0X00);
        }
        DEV_Delay_ms(1);
    }
    EPD_3IN97_TurnOnDisplay();
}


/******************************************************************************
function :	Sends the image buffer in RAM to e-Paper and displays
parameter:
******************************************************************************/
void EPD_3IN97_Display(const UBYTE *Image)
{
    UWORD Width, Height;
    Width = (EPD_3IN97_WIDTH % 8 == 0)? (EPD_3IN97_WIDTH / 8 ): (EPD_3IN97_WIDTH / 8 + 1);
    Height = EPD_3IN97_HEIGHT;

    EPD_3IN97_SendCommand(0x24);
    for (UWORD j = 0; j < Height; j++) {
        for (UWORD i = 0; i < Width; i++) {
            EPD_3IN97_SendData(Image[i + j * Width]);
        }
        DEV_Delay_ms(1);
    }
    EPD_3IN97_TurnOnDisplay();
}

void EPD_3IN97_Display_Base(const UBYTE *Image)
{
    UWORD Width, Height;
    Width = (EPD_3IN97_WIDTH % 8 == 0)? (EPD_3IN97_WIDTH / 8 ): (EPD_3IN97_WIDTH / 8 + 1);
    Height = EPD_3IN97_HEIGHT;

    EPD_3IN97_SendCommand(0x24);
    for (UWORD j = 0; j < Height; j++) {
        for (UWORD i = 0; i < Width; i++) {
            EPD_3IN97_SendData(Image[i + j * Width]);
        }
        DEV_Delay_ms(1);
    }

    EPD_3IN97_SendCommand(0x26);
    for (UWORD j = 0; j < Height; j++) {
        for (UWORD i = 0; i < Width; i++) {
            EPD_3IN97_SendData(Image[i + j * Width]);
        }
        DEV_Delay_ms(1);
    }
    EPD_3IN97_TurnOnDisplay();
}

void EPD_3IN97_Display_Fast(const UBYTE *Image)
{
    UWORD Width, Height;
    Width = (EPD_3IN97_WIDTH % 8 == 0)? (EPD_3IN97_WIDTH / 8 ): (EPD_3IN97_WIDTH / 8 + 1);
    Height = EPD_3IN97_HEIGHT;

    EPD_3IN97_SendCommand(0x24);
    for (UWORD j = 0; j < Height; j++) {
        for (UWORD i = 0; i < Width; i++) {
            EPD_3IN97_SendData(Image[i + j * Width]);
        }
        DEV_Delay_ms(1);
    }
    EPD_3IN97_TurnOnDisplay_Fast();
}

void EPD_3IN97_Display_Fast_Base(const UBYTE *Image)
{
    UWORD Width, Height;
    Width = (EPD_3IN97_WIDTH % 8 == 0)? (EPD_3IN97_WIDTH / 8 ): (EPD_3IN97_WIDTH / 8 + 1);
    Height = EPD_3IN97_HEIGHT;

    EPD_3IN97_SendCommand(0x24);
    for (UWORD j = 0; j < Height; j++) {
        for (UWORD i = 0; i < Width; i++) {
            EPD_3IN97_SendData(Image[i + j * Width]);
        }
        DEV_Delay_ms(1);
    }

    EPD_3IN97_SendCommand(0x26);
    for (UWORD j = 0; j < Height; j++) {
        for (UWORD i = 0; i < Width; i++) {
            EPD_3IN97_SendData(Image[i + j * Width]);
        }
        DEV_Delay_ms(1);
    }
    EPD_3IN97_TurnOnDisplay_Fast();
}

void EPD_3IN97_V2_Display_Window(const UBYTE *Image, UWORD xstart, UWORD ystart, UWORD image_width, UWORD image_heigh)
{
	unsigned long i, j;
	UWORD Width, Height;
	Width = (EPD_3IN97_WIDTH % 8 == 0)? (EPD_3IN97_WIDTH / 8 ): (EPD_3IN97_WIDTH / 8 + 1);
	Height = EPD_3IN97_HEIGHT;
	
	EPD_3IN97_SendCommand(0x24);
	for(i=0; i<Height; i++) {
		for(j=0; j<Width; j++) {
			if(i<image_heigh+ystart && i>=ystart && j<(image_width+xstart)/8 && j>=xstart/8) {
				EPD_3IN97_SendData(Image[(j-xstart/8) + (image_width/8*(i-ystart))]);
			}
			else {
				EPD_3IN97_SendData(0xff);
			}
		}
        DEV_Delay_ms(1);
	}
	EPD_3IN97_TurnOnDisplay();
}

void EPD_3IN97_V2_Display_Window_Base(const UBYTE *Image, UWORD xstart, UWORD ystart, UWORD image_width, UWORD image_heigh)
{
	unsigned long i, j;
	UWORD Width, Height;
	Width = (EPD_3IN97_WIDTH % 8 == 0)? (EPD_3IN97_WIDTH / 8 ): (EPD_3IN97_WIDTH / 8 + 1);
	Height = EPD_3IN97_HEIGHT;
	
	EPD_3IN97_SendCommand(0x24);
	for(i=0; i<Height; i++) {
		for(j=0; j<Width; j++) {
			if(i<image_heigh+ystart && i>=ystart && j<(image_width+xstart)/8 && j>=xstart/8) {
				EPD_3IN97_SendData(Image[(j-xstart/8) + (image_width/8*(i-ystart))]);
			}
			else {
				EPD_3IN97_SendData(0xff);
			}
		}
        DEV_Delay_ms(1);
	}

    EPD_3IN97_SendCommand(0x26);
	for(i=0; i<Height; i++) {
		for(j=0; j<Width; j++) {
			if(i<image_heigh+ystart && i>=ystart && j<(image_width+xstart)/8 && j>=xstart/8) {
				EPD_3IN97_SendData(Image[(j-xstart/8) + (image_width/8*(i-ystart))]);
			}
			else {
				EPD_3IN97_SendData(0xff);
			}
		}
        DEV_Delay_ms(1);
	}
	EPD_3IN97_TurnOnDisplay();
}

/******************************************************************************
function :	Sends the image buffer in RAM to e-Paper and displays
parameter:
******************************************************************************/
void EPD_3IN97_Display_Partial(const UBYTE *Image, UWORD Xstart, UWORD Ystart, UWORD Xend, UWORD Yend)
{
	if((Xstart % 8 + Xend % 8 == 8 && Xstart % 8 > Xend % 8) || Xstart % 8 + Xend % 8 == 0 || (Xend - Xstart)%8 == 0)
    {
        Xstart = Xstart / 8 ;
        Xend = Xend / 8;
    }
    else
    {
        Xstart = Xstart / 8 ;
        Xend = Xend % 8 == 0 ? Xend / 8 : Xend / 8 + 1;
    }
    

    UWORD i, Width;
	Width = Xend -  Xstart;
	UDOUBLE IMAGE_COUNTER = Width * (Yend-Ystart);

    Xend -= 1;
	Yend -= 1;	

    EPD_3IN97_Reset();

    EPD_3IN97_SendCommand(0x18);
    EPD_3IN97_SendData(0x80);

    EPD_3IN97_SendCommand(0x3C);
    EPD_3IN97_SendData(0x80);

	EPD_3IN97_SendCommand(0x44);
    EPD_3IN97_SendData((Xstart*8) & 0xFF);
    EPD_3IN97_SendData(((Xstart*8) >> 8) & 0xFF);
    EPD_3IN97_SendData((Xend*8) & 0xFF);
    EPD_3IN97_SendData(((Xend*8) >> 8) & 0xFF);
	
    EPD_3IN97_SendCommand(0x45);
    EPD_3IN97_SendData(Ystart & 0xFF);
    EPD_3IN97_SendData((Ystart >> 8) & 0xFF);
    EPD_3IN97_SendData(Yend & 0xFF);
    EPD_3IN97_SendData((Yend >> 8) & 0xFF);
    
    EPD_3IN97_SendCommand(0x4E); 
    EPD_3IN97_SendData((Xstart*8) & 0xFF);
    EPD_3IN97_SendData(((Xstart*8) >> 8) & 0xFF);
	
    EPD_3IN97_SendCommand(0x4F);
    EPD_3IN97_SendData(Ystart & 0xFF);
    EPD_3IN97_SendData((Ystart >> 8) & 0xFF);

	EPD_3IN97_SendCommand(0x24);   //Write Black and White image to RAM
    for (i = 0; i < IMAGE_COUNTER; i++) {
	    EPD_3IN97_SendData(Image[i]);
	}

	EPD_3IN97_TurnOnDisplay_Part();
}

void EPD_3IN97_Display_4Gray(const UBYTE *Image)
{
    UDOUBLE i,j,k;
    UBYTE temp1,temp2,temp3;
    UWORD Width, Height;
    Width = (EPD_3IN97_WIDTH % 8 == 0)? (EPD_3IN97_WIDTH / 8 ): (EPD_3IN97_WIDTH / 8 + 1);
    Height = EPD_3IN97_HEIGHT;
    UDOUBLE IMAGE_COUNTER = Width * Height;
    // old  data
    EPD_3IN97_SendCommand(0x24);
    for(i=0; i<IMAGE_COUNTER; i++) { 
        temp3=0;
        for(j=0; j<2; j++) {
            temp1 = Image[i*2+j];
            for(k=0; k<2; k++) {
                temp2 = temp1&0xC0;
                if(temp2 == 0xC0)
                    temp3 |= 0x00;
                else if(temp2 == 0x00)
                    temp3 |= 0x01; 
                else if(temp2 == 0x80)
                    temp3 |= 0x01; 
                else //0x40
                    temp3 |= 0x00; 
                temp3 <<= 1;

                temp1 <<= 2;
                temp2 = temp1&0xC0 ;
                if(temp2 == 0xC0) 
                    temp3 |= 0x00;
                else if(temp2 == 0x00) 
                    temp3 |= 0x01;
                else if(temp2 == 0x80)
                    temp3 |= 0x01; 
                else    //0x40
                    temp3 |= 0x00;	
                if(j!=1 || k!=1)
                    temp3 <<= 1;

                temp1 <<= 2;
            }
        }
        EPD_3IN97_SendData(temp3);
        // printf("%x",temp3);
    }
    DEV_Delay_ms(1);
    EPD_3IN97_SendCommand(0x26); 
    for(i=0; i<IMAGE_COUNTER; i++) {
        temp3=0;
        for(j=0; j<2; j++) {
            temp1 = Image[i*2+j];
            for(k=0; k<2; k++) {
                temp2 = temp1&0xC0 ;
                if(temp2 == 0xC0)
                    temp3 |= 0x00;//white
                else if(temp2 == 0x00)
                    temp3 |= 0x01;  //black
                else if(temp2 == 0x80)
                    temp3 |= 0x00;  //gray1
                else //0x40
                    temp3 |= 0x01; //gray2
                temp3 <<= 1;

                temp1 <<= 2;
                temp2 = temp1&0xC0 ;
                if(temp2 == 0xC0)  //white
                    temp3 |= 0x00;
                else if(temp2 == 0x00) //black
                    temp3 |= 0x01;
                else if(temp2 == 0x80)
                    temp3 |= 0x00; //gray1
                else    //0x40
                    temp3 |= 0x01;	//gray2
                if(j!=1 || k!=1)
                    temp3 <<= 1;

                temp1 <<= 2;
            }
        }
        EPD_3IN97_SendData(temp3);
        // printf("%x",temp3);
    }
    EPD_3IN97_TurnOnDisplay_4GRAY();
}

void EPD_3IN97_WritePicture_4Gray(const UBYTE *Image)
{
    UDOUBLE i,j,k,o;
    UBYTE temp1,temp2,temp3;
    UWORD Width, Height;
	Width = (EPD_3IN97_WIDTH % 8 == 0)? (EPD_3IN97_WIDTH / 8 ): (EPD_3IN97_WIDTH / 8 + 1);
	Height = EPD_3IN97_HEIGHT;

    EPD_3IN97_SendCommand(0x24);
    for(i=0; i<Height; i++) {
        for(o=0; o<Width; o++) {
            if((o < Width/4)&&(i < Height/2))
            {
                temp3=0;
                for(j=0; j<2; j++) {
                    temp1 = Image[(i*Width/4+o)*2+j];
                    for(k=0; k<2; k++) {
                        temp2 = temp1&0xC0;
                        if(temp2 == 0xC0)
                            temp3 |= 0x00;
                        else if(temp2 == 0x00)
                            temp3 |= 0x01; 
                        else if(temp2 == 0x80)
                            temp3 |= 0x01; 
                        else //0x40
                            temp3 |= 0x00; 
                        temp3 <<= 1;

                        temp1 <<= 2;
                        temp2 = temp1&0xC0 ;
                        if(temp2 == 0xC0) 
                            temp3 |= 0x00;
                        else if(temp2 == 0x00) 
                            temp3 |= 0x01;
                        else if(temp2 == 0x80)
                            temp3 |= 0x01; 
                        else    //0x40
                            temp3 |= 0x00;	
                        if(j!=1 || k!=1)
                            temp3 <<= 1;

                        temp1 <<= 2;
                    }

                }
                EPD_3IN97_SendData(temp3);
                // printf("%x",temp3);
            }
            else
            {
                EPD_3IN97_SendData(0x00);
            }
        }
    }

    DEV_Delay_ms(1);
    EPD_3IN97_SendCommand(0x26);
    for(i=0; i<Height; i++) {
        for(o=0; o<Width; o++) {
            if((o < Width/4)&&(i < Height/2))
            {
                for(j=0; j<2; j++) {
                    temp1 = Image[(i*Width/4+o)*2+j];
                    for(k=0; k<2; k++) {
                        temp2 = temp1&0xC0 ;
                        if(temp2 == 0xC0)
                            temp3 |= 0x00;//white
                        else if(temp2 == 0x00)
                            temp3 |= 0x01;  //black
                        else if(temp2 == 0x80)
                            temp3 |= 0x00;  //gray1
                        else //0x40
                            temp3 |= 0x01; //gray2
                        temp3 <<= 1;

                        temp1 <<= 2;
                        temp2 = temp1&0xC0 ;
                        if(temp2 == 0xC0)  //white
                            temp3 |= 0x00;
                        else if(temp2 == 0x00) //black
                            temp3 |= 0x01;
                        else if(temp2 == 0x80)
                            temp3 |= 0x00; //gray1
                        else    //0x40
                            temp3 |= 0x01;	//gray2
                        if(j!=1 || k!=1)
                            temp3 <<= 1;

                        temp1 <<= 2;
                    }
                }
                EPD_3IN97_SendData(temp3);
                // printf("%x",temp3);
            }
            else
            {
                EPD_3IN97_SendData(0x00);
            }
        }
    }
    EPD_3IN97_TurnOnDisplay_4GRAY();
}


/******************************************************************************
function :	Enter sleep mode
parameter:
******************************************************************************/
void EPD_3IN97_Sleep(void)
{
    EPD_3IN97_SendCommand(0x10); //enter deep sleep
    EPD_3IN97_SendData(0x01);
    DEV_Delay_ms(100);
}

/******************************************************************************
 Morning Paper additions: whole pages in one SPI burst, and a partial refresh
 that also tells the panel what was there before (so it survives the panel's sleep).
******************************************************************************/
static void EPD_3IN97_WriteRam(UBYTE cmd, const UBYTE *data, UDOUBLE len)
{
    EPD_3IN97_SendCommand(cmd);
    DEV_Digital_Write(EPD_DC_PIN, 1);
    DEV_SPI_Write_nByte((UBYTE *)data, len);
}

// 1 bit a pixel, 800 x 480, set bit = white
void EPD_3IN97_ShowBW(const UBYTE *bw)
{
    EPD_3IN97_Init();
    EPD_3IN97_WriteRam(0x24, bw, 48000);
    EPD_3IN97_WriteRam(0x26, bw, 48000);
    EPD_3IN97_TurnOnDisplay();
}

// 2 bits a pixel (0 black, 1 dark grey, 2 light grey, 3 white), 800 x 480; scratch = 96,000 spare bytes
void EPD_3IN97_Show4Gray(const UBYTE *g2, UBYTE *scratch)
{
    UBYTE *lo = scratch, *hi = scratch + 48000;
    for (UDOUBLE i = 0; i < 48000; i++) {
        UBYTE a = 0, b = 0;
        for (int k = 0; k < 8; k++) {
            UBYTE px = (g2[i * 2 + (k >> 2)] >> (6 - 2 * (k & 3))) & 3;
            a <<= 1; b <<= 1;
            // as Waveshare's EPD_3IN97_Display_4Gray: black 1/1, white 0/0, the two greys split across the planes
            if (px == 0) { a |= 1; b |= 1; }
            else if (px == 2) { a |= 1; }
            else if (px == 1) { b |= 1; }
        }
        lo[i] = a; hi[i] = b;
    }
    EPD_3IN97_Init_4GRAY();
    EPD_3IN97_WriteRam(0x24, lo, 48000);
    EPD_3IN97_WriteRam(0x26, hi, 48000);
    EPD_3IN97_TurnOnDisplay_4GRAY();
}

// a window of a black/white page: x0, x1 multiples of 8, ends exclusive; data is the window only
void EPD_3IN97_PartialBW(const UBYTE *now, const UBYTE *before, UWORD x0, UWORD y0, UWORD x1, UWORD y1)
{
    UDOUBLE n = (UDOUBLE)(x1 - x0) / 8 * (y1 - y0);
    EPD_3IN97_Reset();
    EPD_3IN97_SendCommand(0x18); EPD_3IN97_SendData(0x80);
    EPD_3IN97_SendCommand(0x3C); EPD_3IN97_SendData(0x80);
    EPD_3IN97_SendCommand(0x44);
    EPD_3IN97_SendData(x0 & 0xFF); EPD_3IN97_SendData(x0 >> 8);
    EPD_3IN97_SendData((x1 - 1) & 0xFF); EPD_3IN97_SendData((x1 - 1) >> 8);
    EPD_3IN97_SendCommand(0x45);
    EPD_3IN97_SendData(y0 & 0xFF); EPD_3IN97_SendData(y0 >> 8);
    EPD_3IN97_SendData((y1 - 1) & 0xFF); EPD_3IN97_SendData((y1 - 1) >> 8);
    for (int plane = 0; plane < 2; plane++) {
        EPD_3IN97_SendCommand(0x4E); EPD_3IN97_SendData(x0 & 0xFF); EPD_3IN97_SendData(x0 >> 8);
        EPD_3IN97_SendCommand(0x4F); EPD_3IN97_SendData(y0 & 0xFF); EPD_3IN97_SendData(y0 >> 8);
        EPD_3IN97_WriteRam(plane ? 0x24 : 0x26, plane ? now : before, n);
    }
    EPD_3IN97_TurnOnDisplay_Part();
}

// a partial refresh of the whole page, set up exactly like a full one (same memory layout),
// with what was there before in the "old" plane: only pixels that changed flip, nothing blinks
void EPD_3IN97_PartialFull(const UBYTE *now, const UBYTE *before)
{
    EPD_3IN97_Init();
    EPD_3IN97_SendCommand(0x3C); EPD_3IN97_SendData(0x80);   // leave the border alone
    EPD_3IN97_SendCommand(0x4E); EPD_3IN97_SendData(0x00); EPD_3IN97_SendData(0x00);
    EPD_3IN97_SendCommand(0x4F); EPD_3IN97_SendData(0x00); EPD_3IN97_SendData(0x00);
    EPD_3IN97_WriteRam(0x26, before, 48000);
    EPD_3IN97_SendCommand(0x4E); EPD_3IN97_SendData(0x00); EPD_3IN97_SendData(0x00);
    EPD_3IN97_SendCommand(0x4F); EPD_3IN97_SendData(0x00); EPD_3IN97_SendData(0x00);
    EPD_3IN97_WriteRam(0x24, now, 48000);
    EPD_3IN97_TurnOnDisplay_Part();
}
