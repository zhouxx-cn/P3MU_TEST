#include <stdio.h>
#include "BoradInfo.h"

// 定义版型数组常量
const stuBoardInfo gstuBoardInfo[] = {
    {eBType_P3MU, HS608_P3MU_BOARD_ID, HS608_P3MU_DEVICE_ID, "P3MU-52PGR-S/W/BT", "GC20C3"}};

// 定义数组大小常量
const unsigned int gstuBoardInfoSize = sizeof(gstuBoardInfo) / sizeof(gstuBoardInfo[0]);

//根据BoardId返回BoardType
const char *PUB_FindBoardTypeInfoById(unsigned long nBoardId)
{
    for (unsigned int i = 0; i < gstuBoardInfoSize; i++)
    {
        if (gstuBoardInfo[i].dwBoardId == nBoardId)
        {
            return (const char *)gstuBoardInfo[i].szBoardType;
        }
    }

    return NULL;
}

//根据BoardId返回DeviceType
unsigned long PUB_FindDeviceTypeInfoById(unsigned long nBoardId)
{
    for (unsigned int i = 0; i < gstuBoardInfoSize; i++)
    {
        if (gstuBoardInfo[i].dwBoardId == nBoardId)
        {
            return gstuBoardInfo[i].nDeviceType;
        }
    }

    return 0;
}

const stuBoardInfo *PUB_GetBoardInfoArray(void)
{
    return gstuBoardInfo;
}

unsigned int PUB_GetBoardInfoCount(void)
{
    return gstuBoardInfoSize;
}
