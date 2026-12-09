#ifndef	_COMMEN_H_
#define	_COMMEN_H_

#include <errno.h>

#define PRTCOLOR
#define MODENAME   "MEMRECORD"

#ifndef TRUE
#define TRUE  1
#endif

#ifndef FALSE
#define FALSE 0
#endif

#define MAX_CHANNEL_CNT 16

#define SDK_INIT_MAGIC  0x13145200

#define	HIEASY_FREE(a)\
{\
    if ((a) != NULL)\
    {\
        free((a));\
        (a) = NULL;\
    }\
}

#define	HIEASY_FCLOSE(a)\
{\
    if ((a) != NULL)\
    {\
        fclose((a));\
        (a) = NULL;\
    }\
}

#define	HIEASY_CLOSE(a)\
{\
    if ((a) > 0)\
    {\
        close((a));\
        (a) = 0;\
    }\
}

#define COUNT_REAL_INTERVAL(a, b, c)\
{\
    if ((b) >= (c))\
        (a) = (b) - (c);\
    else\
        (a) = (c) - (b);\
    if ((a) >= 0x80000000)\
        (a) = 0xFFFFFFFF - (a);\
}

#define MAX_FRMAESIZE   (512 * 1024)	                    //最大的一帧Size


#define		QCIFIFrames                 (0x0010)
#define		QCIFPFrames                 (0x0040)


#define		HIGHEASY_ADPCM_IMA			(6)

#define FILE_HEAD_LENTH     (sizeof(MPEG4FILEHEADER))	    //文件头的长度
#define FRAME_HEAD_LENTH    (sizeof(H264DATAPACKETHEADER))	//帧头的长度
#define STARTCODE                       0xB7010000
#define Index_End_Flag                  0x12345678
#define I_Frame_Index_Num               1800
#include <pthread.h>

/* SDK接口资源 */
typedef struct
{
	int m_bSDKInit;				//SDK是否初始化
	int m_bSDKInitLock;			//SDK入口与出口函数互斥
} SDK_ResInfo_t;

/* 文件索引信息 */
typedef struct tagIndex_File
{
	int I_Frame_Num;			//当前文件中第几个I帧
	int I_FRAME_Pos;			//I帧在文件中的偏移
} Index_File, *PIndex_File;

#endif

