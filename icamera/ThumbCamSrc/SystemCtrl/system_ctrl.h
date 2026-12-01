#ifndef __SYSTEM_CTRL_H__
#define __SYSTEM_CTRL_H__

#ifdef __cplusplus
extern "C"
{
#endif

/*!
*  \brief 添加一个监控任务
*  \param nMaxNotifyTimeSpace 输入参数，通知消息最大时间间隔，超过该时间没有收到消息，设备将被重启， 单位为秒。
*  \param pnTaskID 输出参数，分配的任务ID
*  \param szTaskName 任务名字,以供后面输出提供给使用者看
*/
int WATCH_AddTask(int nMaxNotifyTimeSpace, int *pnTaskID, char *szTaskName);

/*!
*  \brief 删除一个监控任务
*  \param nTaskID 被监控任务的ID，该ID为任务添加时，由守护进程自动分配
*/
int WATCH_RemoveTask(int nTaskID);

/*!
*  \brief 由被监控任务调用，通知守护进程，被监控任务还在正常运行
*  \param nTaskID 被监控任务的ID，该ID为任务添加时，由守护进程自动分配
*/
int WATCH_NotifyTaskLive(int nTaskID);

int init_watchdog(void);

#ifdef __cplusplus
}
#endif

#endif /* __SYSTEM_CTRL_H__ */