#ifndef __SYSCTRL_COMMON_H_
#define __SYSCTRL_COMMON_H_

#include "LogManager.h"

#define SC_LOG_E(format...) LOG_E(LOG_MODULE_SYS, format)
#define SC_LOG_W(format...) LOG_W(LOG_MODULE_SYS, format)
#define SC_LOG_I(format...) LOG_I(LOG_MODULE_SYS, format)
#define SC_LOG_D(format...) LOG_D(LOG_MODULE_SYS, format)

#endif /* __SYSCTRL_COMMON_H_ */
