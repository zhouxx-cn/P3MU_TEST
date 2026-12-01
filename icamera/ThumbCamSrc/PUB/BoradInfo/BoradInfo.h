#ifndef __PUB_BOARD_INFO_H__
#define __PUB_BOARD_INFO_H__

/****************根据版型添加宏定义****************************/
#define HS608_P3MU_BOARD_ID 0x2174

/**************************************************************/

/* 注意：每次添加一个新的版型，都要在下面添加一个新的类型 */
/****************根据版型添加宏定义****************************/
#define HS608_P3MU_DEVICE_ID 0x518E

/**************************************************************/

/**************************************
注意该枚举和gstuBoardInfo数组中严格对应
下标从0开始，不允许随意更改顺序  
**************************************/
typedef enum
{
    eBType_P3MU = 0
} eBoardTypeSet;

typedef struct tagBoardInfo
{
    eBoardTypeSet eBtypeNum;
    unsigned long dwBoardId;
    unsigned long nDeviceType;
    unsigned char szBoardType[32];
    unsigned char szSensorName[32];
} stuBoardInfo, *pBoardInfo;

// 声明为外部常量
extern const stuBoardInfo gstuBoardInfo[];
extern const unsigned int gstuBoardInfoSize;

//根据BoardId返回BoardType
const char *PUB_FindBoardTypeInfoById(unsigned long nBoardId);

//根据BoardId返回DeviceType
unsigned long PUB_FindDeviceTypeInfoById(unsigned long nBoardId);

#endif