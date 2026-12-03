#ifndef __MYSYSTEM_H__
#define __MYSYSTEM_H__

/*!
* 执行shell命令的接口函数.
* 执行成功返回0，否则返回非0.
*/

#ifdef __cplusplus
extern "C"
{
#endif

int mysystem(const char *cmdstring);

#ifdef __cplusplus
}
#endif

#endif // __MYSYSTEM_H__