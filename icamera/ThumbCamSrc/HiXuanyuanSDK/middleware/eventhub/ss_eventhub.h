/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2012-2021. All rights reserved.
 */

#ifndef OT_EVENT_HUB_H
#define OT_EVENT_HUB_H
#include "ot_mw_type.h"
#include "ot_error_def.h"
#include "ot_defs.h"
#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif

/** \addtogroup     EVTHUB */
/** @{ */ /** <!-- [EVTHUB] */

typedef enum APP_EVTHUB_ERR_CODE_E {
    /* general error code */
    APP_EVTHUB_ERR_HANDLE_INVALID = 0x40,   /* EVTHUB handle invalid */
    APP_EVTHUB_ERR_INVALID_ARG = 0x41,      /* param is null or invalid */
    APP_EVTHUB_ERR_MALLOC_FAIL = 0x42,      /* malloc memory fail */
    APP_EVTHUB_ERR_CREATE = 0x43,           /* create fail */
    APP_EVTHUB_ERR_DESTROY = 0x44,          /* destory fail */
    APP_EVTHUB_ERR_NOT_CREATE = 0x45,       /* not created */
    APP_EVTHUB_ERR_EVENT_NO_RIGEST = 0x46,  /* state not exist */
    APP_EVTHUB_ERR_NO_EVENT_HISTORY = 0x47, /* no history */
    APP_EVTHUB_ERR_MSGHDL_SEND = 0x48,      /* send msg error */
    APP_EVTHUB_ERR_BUTT = 0xFF
} OT_APP_EVTHUB_ERR_CODE_E;

/* general error code */
#define OT_ERR_EVTHUB_NULL_PTR       OT_APP_DEF_ERR(OT_APPID_EVTHUB, APP_ERR_LEVEL_ERROR, APP_ERR_NULL_PTR)
#define OT_ERR_EVTHUB_NOT_INIT       OT_APP_DEF_ERR(OT_APPID_EVTHUB, APP_ERR_LEVEL_ERROR, APP_ERR_SYS_NOTREADY)
#define OT_ERR_EVTHUB_HANDLE_INVALID OT_APP_DEF_ERR(OT_APPID_EVTHUB, APP_ERR_LEVEL_ERROR, \
    APP_EVTHUB_ERR_HANDLE_INVALID)
#define OT_ERR_EVTHUB_INVALIDARG      OT_APP_DEF_ERR(OT_APPID_EVTHUB, APP_ERR_LEVEL_ERROR, APP_EVTHUB_ERR_INVALID_ARG)
#define OT_ERR_EVTHUB_MALLOC          OT_APP_DEF_ERR(OT_APPID_EVTHUB, APP_ERR_LEVEL_ERROR, APP_EVTHUB_ERR_MALLOC_FAIL)
#define OT_ERR_EVTHUB_CREATE          OT_APP_DEF_ERR(OT_APPID_EVTHUB, APP_ERR_LEVEL_ERROR, APP_EVTHUB_ERR_CREATE)
#define OT_ERR_EVTHUB_DESTROY         OT_APP_DEF_ERR(OT_APPID_EVTHUB, APP_ERR_LEVEL_ERROR, APP_EVTHUB_ERR_DESTROY)
#define OT_ERR_EVTHUB_NOT_CREATE      OT_APP_DEF_ERR(OT_APPID_EVTHUB, APP_ERR_LEVEL_ERROR, APP_EVTHUB_ERR_NOT_CREATE)
#define OT_ERR_EVTHUB_EVENT_NO_REGISTER OT_APP_DEF_ERR(OT_APPID_EVTHUB, APP_ERR_LEVEL_ERROR, \
    APP_EVTHUB_ERR_EVENT_NO_RIGEST)
#define OT_ERR_EVTHUB_NO_EVENT_HISTORY OT_APP_DEF_ERR(OT_APPID_EVTHUB, APP_ERR_LEVEL_ERROR, \
    APP_EVTHUB_ERR_NO_EVENT_HISTORY)
#define OT_ERR_EVTHUB_MSGHDL_SEND OT_APP_DEF_ERR(OT_APPID_EVTHUB, APP_ERR_LEVEL_ERROR, APP_EVTHUB_ERR_MSGHDL_SEND)

#define MODULE_NAME_EVTHUB  "EVTHUB"

#define EVENT_PAYLOAD_LEN               (512)
#define OT_EVTHUB_SUBSCRIBE_NAME_LEN    (16)
#define OT_EVTHUB_MESSAGEQUEUE_MAX_SIZE (32)

typedef TD_U32 OT_EVENT_ID;

typedef struct {
    OT_EVENT_ID EventID;
    TD_S32 arg1;
    TD_S32 arg2;
    TD_S32 s32Result;
    TD_U64 u64CreateTime;
    TD_CHAR aszPayload[EVENT_PAYLOAD_LEN];
} OT_EVENT_S;

typedef struct {
    TD_CHAR azName[OT_EVTHUB_SUBSCRIBE_NAME_LEN];
    TD_S32 (*SS_EVTHUB_EVENTPROC_FN_PTR)(const OT_EVENT_S *pEvent, const TD_VOID *argv);
    TD_VOID *argv;
    TD_BOOL bSync;
} OT_SUBSCRIBER_S;

/**
  *    @brief init eventhub model
  *
  *    init eventhub model, this model is single Instance.
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_Init(TD_VOID);

/**
  *    @brief deinit eventhub model
  *
  *    deinit eventhub model
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_Deinit(TD_VOID);

/**
  *    @brief register event id
  *
  *    register event id
  *    @param[in]  EventID: event ID
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_Register(OT_EVENT_ID EventID);

/**
  *    @brief unregister event id
  *
  *    unregister event id
  *    @param[in]  EventID: event ID
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_UnRegister(OT_EVENT_ID EventID);

/**
  *    @brief publish event
  *
  *    publish event
  *    @param[in]  pEvent: event point
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_Publish(const OT_EVENT_S *pEvent);

/**
  *    @brief create subscriber
  *
  *    create subscriber
  *    @param[in]  pstSubscriber: point of subscriber attribute
  *    @param[out]  ppSubscriber: the handle of subscriber
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_CreateSubscriber(const OT_SUBSCRIBER_S *pstSubscriber, TD_MW_PTR *ppSubscriber);

/**
  *    @brief destroy subscriber
  *
  *    destroy subscriber
  *    @param[in]  pSubscriber: the handle of subscriber
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_DestroySubscriber(TD_MW_PTR pSubscriber);

/**
  *    @brief subscribe event
  *
  *    subscribe event
  *    @param[in]  pSubscriber: subscribe handle
  *    @param[in]  EventID: event ID
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_Subscribe(TD_MW_PTR pSubscriber, OT_EVENT_ID EventID);

/**
  *    @brief unsubscribe event
  *
  *    unsubscribe event
  *    @param[in]  pSubscriber: subscribe handle
  *    @param[in]  EventID: event ID
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_UnSubscribe(TD_MW_PTR pSubscriber, OT_EVENT_ID EventID);

/**
  *    @brief get event history
  *
  *    get event history
  *    @param[in]  EventID: event id
  *    @param[out] pEvent: point of event
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_GetEventHistory(TD_S32 EventID, OT_EVENT_S *pEvent);

/**
  *    @brief set enable
  *
  *    set enable
  *    @param[in]  bFlag: flag
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_SetEnabled(TD_BOOL bFlag);

/**
  *    @brief get enable
  *
  *    get enable
  *    @param[out] pFlag: point of flag
  *    @return     0 success, non-zero error code
 */
TD_S32 SS_EVTHUB_GetEnabled(TD_BOOL *pFlag);

/**
  *    @brief enable uproc
 */
TD_VOID SS_EVTHUB_EnableProc();

/**
  *    @brief disable uproc
 */
TD_VOID SS_EVTHUB_DisableProc();

/** @} */ /** <!-- ==== EVTHUB End ==== */
#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif
#endif
