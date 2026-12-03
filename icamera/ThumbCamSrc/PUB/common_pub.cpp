#include <iostream>
#include <sys/statvfs.h>
#include <fstream>
#include <string.h>
#include <sys/time.h>
#include <stdarg.h>
#include <unistd.h>

#include "common_pub.h"
#include "LogManager.h"
#include "mysystem.h"
#include "global_macro.h" //全工程宏定义
#include "global_filepath.h"

#define MAX_LOG_LINE (64)
#define DEV_REBOOT_LOG "/mnt/mtd/config/.RebootResult"
static const char *MY_DESCRIBE[REBOOT_RESULT_MAX] = {"Upgrade reboot", "Upgrade timeout", "Remote reboot",
                                                     "Manual reboot", "Watchdog reboot"};

static int GetFileLines(const char *pFile)
{
    if (NULL == pFile)
    {
        fprintf(stderr, "NULL POINTER EXCEPTION\n");
        return -1;
    }

    FILE *fp = NULL;
    char buf_line[512] = {0};
    int lines = 0;

    fp = fopen(pFile, "r");
    if (NULL == fp)
    {
        fprintf(stderr, "Fail to fopen %s: %s\n", pFile, strerror(errno));
        return 0;
    }

    while (!feof(fp))
    {
        fgets(buf_line, sizeof(buf_line), fp);
        lines++;
    }

    fclose(fp);
    fp = NULL;

    return lines;
}

static int WriteLog(const char *pFile, const char *format, ...)
{
    if (!pFile)
    {
        printf("NULL POINTER EXCEPTION!\n");
        return -1;
    }

    int lines = 0;
    FILE *fp = NULL;

    lines = GetFileLines(pFile);
    if (lines >= MAX_LOG_LINE)
    {
        fp = fopen(pFile, "r+");
    }
    else
    {
        fp = fopen(pFile, "a+");
    }

    if (!fp)
    {
        fprintf(stderr, "Fail to fopen %s: %s\n", pFile, strerror(errno));
        return -1;
    }

    va_list arg;
    int done = 0;

    va_start(arg, format);

    //获取当前时间段信息
    struct tm tm_log;
    time_t time_log = time(NULL);
    localtime_r(&time_log, &tm_log);

    fprintf(fp, "[%04d-%02d-%02d %02d:%02d:%02d] ", tm_log.tm_year + 1900, tm_log.tm_mon + 1, tm_log.tm_mday,
            tm_log.tm_hour, tm_log.tm_min, tm_log.tm_sec);

    done = vfprintf(fp, format, arg);
    va_end(arg);

    fflush(fp);
    fclose(fp);
    fp = NULL;

    return done;
}

void RebootLinux(eRebootResult nResult)
{
    printf("[%s %d] Will RebootLinux! nResult[%d]\n", __FUNCTION__, __LINE__, nResult);
    WriteLog(DEV_REBOOT_LOG, "%s", MY_DESCRIBE[nResult]);

    mysystem("dmesg");
    mysystem("logcat &");

    /* TODO: 重启之前，需要停止录像 */

    mysystem("sync");
    sleep(1);

    CreateFlagFile(NEED_REBOOT_FLAG);
    mysystem("reboot -f");
}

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
int PubFunc_deleteNewlineInString(char *string, int stringMaxLen)
{
    if (NULL == string)
    {
        printf("ERR:string is NULL\n");
        return -1;
    }

    size_t tail = strlen(string);

    if (0 == tail)
    {
        return 0;
    }

    if (tail > (unsigned int)stringMaxLen)
    {
        printf("ERR:%s length(%d) > %d\n", string, tail, stringMaxLen);
        return -1;
    }

    // 检查最后一个字符是否为换行符
    if ((tail >= 1) && ('\n' == string[tail - 1]))
    {
        string[tail - 1] = '\0';
        if ((tail >= 2) && ('\r' == string[tail - 2]))
        {
            string[tail - 2] = '\0';
        }
    }

    return 0;
}

/*@ preif 执行命令并将结果存储到result字符串中
 *@ param [in] cmd 要执行的命令
 *@ param [in] result 命令输出的结果
 *@ param [in] len  result的长度
 *@ return  0 成功
 *@       -1 出错
 */
int ShellCmdOut(const char *cmd, char *result, int len)
{
    if (!cmd || !strlen(cmd) || len <= 0)
    {
        return -1;
    }
    memset(result, 0, len);

    char fileName[64] = {0};
    char command[256] = {0};
    struct timeval now = {0, 0};
    int ret = 0;
    FILE *fp = NULL;

    gettimeofday(&now, NULL);

    snprintf(fileName, sizeof(fileName), "/tmp/.ShellCmdOut%lld", now.tv_usec);
    snprintf(command, sizeof(command), "%s > %s", cmd, fileName);
    mysystem(command);

    if ((fp = fopen(fileName, "r")) == NULL)
    {
        fprintf(stderr, "Fail to fopen %s\n", fileName);
        ret = -1;
    }
    else
    {
        fread(result, sizeof(char), len - 1, fp);
        if (fclose(fp))
        {
            perror("fclose");
            ret = -1;
        }
    }

    unlink(fileName);

    return ret;
}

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
int IsStringInCommand(const char *command, const char *string)
{
    int iRet = 0;
    FILE *fp = NULL;
    char buf[1024] = {0};
    char fileName[64] = {0};
    char command2[256] = {0};
    struct timeval now = {0, 0};

    gettimeofday(&now, NULL);

    snprintf(fileName, sizeof(fileName), "/tmp/.command%lld", now.tv_usec);
    snprintf(command2, sizeof(command2), "%s > %s", command, fileName);
    mysystem(command2);

    /* 将获取到的信息放到缓冲区buf中 */
    if ((fp = fopen(fileName, "r")) == NULL)
    {
        fprintf(stderr, "Fail to fopen %s\n", fileName);
        unlink(fileName);
        return -1;
    }

    while (fgets(buf, sizeof(buf), fp) != NULL)
    {
        if (buf[strlen(buf) - 1] == '\n')
        {
            buf[strlen(buf) - 1] = '\0';
        }

        char *point = strcasestr(buf, string);
        if (point == NULL)
        {
            iRet = 0;
            continue;
        }
        else
        {
            iRet = 1;
            break;
        }
    }
    if (fclose(fp) == -1)
    {
        perror("fclose");
        iRet = -1;
    }
    unlink(fileName);

    return iRet;
}

/*-******************************************************************
在str1字符串中，找到第一个'-'的位置，拼接字符串str2，输出
--------------------------
参数 outstr[out]:输出结果字符串
参数 outstrlen[in]:输出结果字符串长度
--------------------------
返回 ：0-成功，-1-失败（缓冲区不足）
*******************************************************************-*/
int InsertStringAtFirstDash(const char *str1, const char *str2, char *outstr, unsigned int outstrlen)
{
    // 参数检查
    if (str1 == NULL || str2 == NULL || outstr == NULL || outstrlen == 0)
    {
        return -1;
    }

    const char *dashPos = strchr(str1, '-');

    if (dashPos == NULL)
    {
        // 直接拼接
        int result = snprintf(outstr, outstrlen, "%s%s", str1, str2);
        return (result < 0 || (unsigned int)result >= outstrlen) ? -1 : 0;
    }
    else
    {
        // 计算插入位置
        size_t prefixLen = dashPos - str1;

        // 分步构建，确保安全
        int written = 0;

        // 复制前缀
        written = snprintf(outstr, outstrlen, "%.*s", (int)prefixLen, str1);
        if (written < 0 || (unsigned int)written >= outstrlen)
            return -1;

        // 拼接str2
        unsigned int remaining = outstrlen - written;
        written += snprintf(outstr + written, remaining, "%s", str2);
        if (written < 0 || (unsigned int)written >= outstrlen)
            return -1;

        // 拼接剩余部分
        remaining = outstrlen - written;
        snprintf(outstr + written, remaining, "%s", dashPos);
    }

    return 0;
}

void print_frame_header(void *pheader)
{
    LPPRIVATEFRAMEHEADER header = (LPPRIVATEFRAMEHEADER)pheader;

    OPEN_LOG_I("FrameNo:[%u] byLoadType:[0x%02X] ShowTime[%u] TimeSec[%lu] Chn[%u] Len[%u]\n", header->FrameNo,
               header->FrameType, header->ShowTime, header->u32RealTimeSec, header->uReserved, header->nOverloadLen);
}

int IsProductMode(void)
{
    return ((access(PRODUCTTEST_FILE, F_OK) == 0) ? 1 : 0);
}