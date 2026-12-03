#ifndef __RTSP_DEBUG_H__
#define __RTSP_DEBUG_H__

/*!
 * \file rtsp_debug.h
 * \brief 调试用 RTSP 服务（标准产品不开启）
 *
 * 仅用于本地调试拉取主码流：从 CircleQueue 循环缓冲区取主码流，
 * 通过 RTSP 服务对外发送，访问地址 rtsp://<设备IP>:8554/live/0。
 *
 * 由 profile 的 SUPPORT_RTSP_DEBUG 宏控制编译（默认关闭），
 * 开启后在主程序启动流程中调用 rtsp_debug_init()。
 */

#ifdef __cplusplus
extern "C"
{
#endif

/*!
 *  @brief 启动调试 RTSP 服务：创建 RTSP 服务端并起拉流线程
 *  @return 0成功，其他为错误
 *  @note 拉流线程内部等待 CircleQueue 就绪后自动开始取流；
 *        重复调用直接返回0
 */
int rtsp_debug_init(void);

/*!
 *  @brief 停止调试 RTSP 服务：停拉流线程并释放 RTSP 资源
 */
void rtsp_debug_deinit(void);

#ifdef __cplusplus
}
#endif

#endif
