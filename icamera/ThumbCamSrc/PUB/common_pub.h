#ifndef __COMMON_PUB_H__
#define __COMMON_PUB_H__ /* 存放公共接口 */

/* 本实现为 C++(common_pub.cpp)，供 C/C++ 模块共同调用 */
#ifdef __cplusplus
extern "C"
{
#endif

/* 设备重启原因 */
typedef enum
{
    REBOOT_UPLOAD = 0,           // 升级重启
    REBOOT_UPLOAD_TIMEOUT = 1,   // 升级超时
    REBOOT_REMOTE_OPERATION = 2, // 远程重启操作
    REBOOT_MANUAL_OPERATION = 3, // 手动重启操作
    REBOOT_WATCHDOG = 4,         // 看门狗重启
    REBOOT_RESULT_MAX
} eRebootResult;
void RebootLinux(eRebootResult nResult);

/**
********************************************************************************
* @函数功能: 删除字符串最后的回车换行符(\r\n跟\n)
* @作者    : HL.LIU
* @param[in] *string
* @param[in] stringMaxLen
* @返回值  :
* @其他    :
********************************************************************************
*/
int PubFunc_deleteNewlineInString(char *string, int stringMaxLen);

/*@ preif 执行命令并将结果存储到result字符串中
*@ param [in] cmd 要执行的命令
*@ param [in] result 命令输出的结果
*@ param [in] len  result的长度
*@ return  0 成功
*@       -1 出错
*/
int ShellCmdOut(const char *cmd, char *result, int len);

/*@ preif 在命令command的输出中寻找字符串string
*@ param [in] command 要执行的命令
*@ param [in] string  要寻找的字符串(忽略大小写)
*@ return 0 不存在该字符串
*@       1 存在该字符串
*@      -1 出错
*@ note  忽略字符串的大小写，如果不想忽略，则可以用strstr代替strcasestr
*@      使用strcasestr的时候，要使用宏_GNU_SOURCE，否则会出现警告(不影响使用)
*@      可以拓展成命令行字符串的定位
*/
int IsStringInCommand(const char *command, const char *string);

/*-******************************************************************
在str1字符串中，找到第一个'-'的位置，拼接字符串str2，输出
--------------------------
参数 outstr[out]:输出结果字符串
参数 outstrlen[in]:输出结果字符串长度
--------------------------
返回 ：0-成功，-1-失败（缓冲区不足）
*******************************************************************-*/
int InsertStringAtFirstDash(const char *str1, const char *str2, char *outstr, unsigned int outstrlen);

/* 私有帧头信息 */
typedef struct tagPrivateFrameHeader
{
    unsigned int DataPacketStartCode; // 固定为0xB7010000
    unsigned int FrameNo;             // 媒体数据包的序号(音视频独立编号)
    unsigned char FrameType;          // 帧类型(0x01: 视频I帧, 0x02: 视频P帧, 0x08:音频帧)
    unsigned char byLoadType;         // 负载类型(0x00: H264, 0x01: G711A, 0x02: G711U, 0x04: H265, 0x05: MJPEG, 0x06: AAC)
    unsigned int ShowTime;            // 表示媒体数据包相对于上一帧的偏差时间(频率90Khz)
    unsigned long u32RealTimeSec;     // 表示媒体数据包的绝对时间(单位:秒)
    unsigned long u32RealTimeUSec;    // 表示媒体数据包的绝对时间(单位:微秒)
    unsigned short uReserved;         // 保留字段
    unsigned int nOverloadLen;        // 表示媒体数据包的数据长度
} __attribute__((packed)) PRIVATEFRAMEHEADER, *LPPRIVATEFRAMEHEADER;
void print_frame_header(void *pheader);

/* 是否为产测模式 */
int IsProductMode(void);

#ifdef __cplusplus
}
#endif

#endif