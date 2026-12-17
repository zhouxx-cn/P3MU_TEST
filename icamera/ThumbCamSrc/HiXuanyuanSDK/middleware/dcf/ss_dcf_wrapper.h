/*
 * Copyright (c) 2020 Shenshu Technologies CO., LIMITED.
 */

#ifndef OT_DCF_WRAPPER_H
#define OT_DCF_WRAPPER_H
#include "ot_defs.h"
#include "ot_error_def.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* __cplusplus */
typedef enum APP_DCF_WRAPPER_ERR_CODE_E {
    APP_DCF_WRAPPER_ERR_NULL_PTR = 0x40,
    APP_DCF_WRAPPER_ERR_ILLEGAL_PARAM = 0x41,
    APP_DCF_WRAPPER_ERR_REINIT = 0x42,
    APP_DCF_WRAPPER_ERR_NOT_INIT = 0x43,

    APP_DCF_WRAPPER_ERR_INVALID_INDEX = 0x50,
    APP_DCF_WRAPPER_ERR_NOT_ENOUGH_INDEX = 0x51,
    APP_DCF_WRAPPER_ERR_INSTANCE_NOT_DESTROY = 0x52,
    APP_DCF_WRAPPER_ERR_SCAN_THREAD_CREATE_FAILURE = 0x53,
    APP_DCF_WRAPPER_ERR_LAST_DIR_NOT_SCANDONE = 0x54,
    APP_DCF_WRAPPER_ERR_FIRST_DIR_NOT_SCANDONE = 0x55,
    APP_DCF_WRAPPER_ERR_ALL_DIR_NOT_SCANDONE = 0x56,
    APP_DCF_WRAPPER_ERR_SCAN_FAILURE = 0x57,

    APP_DCF_WRAPPER_ERR_ROOT_ENOTDIR = 0x60,
    APP_DCF_WRAPPER_ERR_ROOT_ENOENT = 0x61,
    APP_DCF_WRAPPER_ERR_ROOT_ALREADY_OCCUPIED = 0x62,
    APP_DCF_WRAPPER_ERR_IMAGEROOT_ENOTDIR = 0x63,
    APP_DCF_WRAPPER_ERR_IMAGEROOT_ENOENT = 0x64,
    APP_DCF_WRAPPER_ERR_DIR_ENOTDIR = 0x65,
    APP_DCF_WRAPPER_ERR_DIR_ENOENT = 0x66,
    APP_DCF_WRAPPER_ERR_DIR_NOT_EXIST = 0x67,

    APP_DCF_WRAPPER_ERR_MAKE_DIR_FAILURE = 0x71,
    APP_DCF_WRAPPER_ERR_NOT_ENOUGH_DIR = 0x72,

    APP_DCF_WRAPPER_ERR_NOT_ENOUGH_SIZE = 0x80,
    APP_DCF_WRAPPER_ERR_NOT_ENOUGH_MEMORY = 0x81,
    APP_DCF_WRAPPER_ERR_SYSTEM_CALL_FAILURE = 0x82,

    APP_DCF_WRAPPER_ERR_EMPTY_DB = 0x90,
    APP_DCF_WRAPPER_ERR_NO_NEXT = 0x91,
    APP_DCF_WRAPPER_ERR_NO_PREV = 0x92,

    APP_DCF_WRAPPER_ERR_EMPTY_GRP = 0xa0,
    APP_DCF_WRAPPER_ERR_UNKNOW_CUR_GRP = 0xa1,

    APP_DCF_WRAPPER_ERR_UNKNOW_CUR_OBJ = 0xb0,
    APP_DCF_WRAPPER_ERR_INVALID_OBJ_TYPE_INDEX = 0xb1,
    APP_DCF_WRAPPER_ERR_BUSY_OBJ = 0xb2,
    APP_DCF_WRAPPER_ERR_OBJ_NOT_EXIST = 0xb3,
    APP_DCF_WRAPPER_ERR_OBJ_ALREADY_EXIST = 0xb4,

    APP_DCF_WRAPPER_ERR_INVALID_FILEPATH = 0xc1,
    APP_DCF_WRAPPER_ERR_NOT_MAIN_FILE = 0xc2,

    APP_DCF_WRAPPER_ERR_BUTT = 0xFF
} OT_APP_DCF_WRAPPER_ERR_CODE_E;

#define OT_ERR_DCF_WRAPPER_NULL_PTR \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_NULL_PTR)
#define OT_ERR_DCF_WRAPPER_ILLEGAL_PARAM \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_ILLEGAL_PARAM)
#define OT_ERR_DCF_WRAPPER_REINIT OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_REINIT)
#define OT_ERR_DCF_WRAPPER_NOT_INIT \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_NOT_INIT)
#define OT_ERR_DCF_WRAPPER_INVALID_INDEX \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_INVALID_INDEX)
#define OT_ERR_DCF_WRAPPER_NOT_ENOUGH_INDEX \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_NOT_ENOUGH_INDEX)
#define OT_ERR_DCF_WRAPPER_INSTANCE_NOT_DESTROY \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_INSTANCE_NOT_DESTROY)
#define OT_ERR_DCF_WRAPPER_SCAN_THREAD_CREATE_FAILURE \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_SCAN_THREAD_CREATE_FAILURE)
#define OT_ERR_DCF_WRAPPER_LAST_DIR_NOT_SCANDONE \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_LAST_DIR_NOT_SCANDONE)
#define OT_ERR_DCF_WRAPPER_FIRST_DIR_NOT_SCANDONE \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_FIRST_DIR_NOT_SCANDONE)
#define OT_ERR_DCF_WRAPPER_ALL_DIR_NOT_SCANDONE \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_ALL_DIR_NOT_SCANDONE)
#define OT_ERR_DCF_WRAPPER_SCAN_FAILURE \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_SCAN_FAILURE)

#define OT_ERR_DCF_WRAPPER_ROOT_ENOTDIR \
    OT_APP_DEF_ERR(OT_APPID_DCF, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_ROOT_ENOTDIR)
#define OT_ERR_DCF_WRAPPER_ROOT_ENOENT \
    OT_APP_DEF_ERR(OT_APPID_DCF, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_ROOT_ENOENT)
#define OT_ERR_DCF_WRAPPER_ROOT_ALREADY_OCCUPIED \
    OT_APP_DEF_ERR(OT_APPID_DCF, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_ROOT_ALREADY_OCCUPIED)
#define OT_ERR_DCF_WRAPPER_IMAGEROOT_ENOTDIR \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_IMAGEROOT_ENOTDIR)
#define OT_ERR_DCF_WRAPPER_IMAGEROOT_ENOENT \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_IMAGEROOT_ENOENT)
#define OT_ERR_DCF_WRAPPER_DIR_ENOTDIR \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_DIR_ENOTDIR)
#define OT_ERR_DCF_WRAPPER_DIR_ENOENT \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_DIR_ENOENT)
#define OT_ERR_DCF_WRAPPER_DIR_NOT_EXIST \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_DIR_NOT_EXIST)

#define OT_ERR_DCF_WRAPPER_MAKE_DIR_FAILURE \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_MAKE_DIR_FAILURE)
#define OT_ERR_DCF_WRAPPER_NOT_ENOUGH_DIR \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_NOT_ENOUGH_DIR)
#define OT_ERR_DCF_WRAPPER_NOT_ENOUGH_SIZE \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_NOT_ENOUGH_SIZE)
#define OT_ERR_DCF_WRAPPER_NOT_ENOUGH_MEMORY \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_NOT_ENOUGH_MEMORY)
#define OT_ERR_DCF_WRAPPER_SYSTEM_CALL_FAILURE \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_SYSTEM_CALL_FAILURE)

#define OT_ERR_DCF_WRAPPER_EMPTY_DB \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_EMPTY_DB)
#define OT_ERR_DCF_WRAPPER_NO_NEXT \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_NO_NEXT)
#define OT_ERR_DCF_WRAPPER_NO_PREV \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_NO_PREV)
#define OT_ERR_DCF_WRAPPER_EMPTY_GRP \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_EMPTY_GRP)
#define OT_ERR_DCF_WRAPPER_UNKNOW_CUR_GRP \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_UNKNOW_CUR_GRP)
#define OT_ERR_DCF_WRAPPER_UNKNOW_CUR_OBJ \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_UNKNOW_CUR_OBJ)
#define OT_ERR_DCF_WRAPPER_INVALID_OBJ_TYPE_INDEX \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_INVALID_OBJ_TYPE_INDEX)
#define OT_ERR_DCF_WRAPPER_BUSY_OBJ \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_BUSY_OBJ)
#define OT_ERR_DCF_WRAPPER_OBJ_NOT_EXIST \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_OBJ_NOT_EXIST)
#define OT_ERR_DCF_WRAPPER_OBJ_ALREADY_EXIST \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_OBJ_ALREADY_EXIST)

#define OT_ERR_DCF_WRAPPER_INVALID_FILEPATH \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_INVALID_FILEPATH)
#define OT_ERR_DCF_WRAPPER_NOT_MAIN_FILE \
    OT_APP_DEF_ERR(OT_APPID_DCF_WRAPPER, APP_ERR_LEVEL_ERROR, APP_DCF_WRAPPER_ERR_NOT_MAIN_FILE)

#define OT_DCF_WRAPPER_MAX_INSTANCE          4
#define OT_DCF_WRAPPER_MAX_OBJ_TYPE_CNT      16
#define OT_DCF_WRAPPER_MAX_FILE_CNT_IN_OBJ   6
#define OT_DCF_WRAPPER_MAX_FILE_PATH_LENGTH  256
#define OT_DCF_WRAPPER_MAX_ROOT_PATH_LENGTH  229 /* "/DCIM/XXXHSCAM/NOMR0001.MP4" has occupied 27bit */
#define OT_DCF_WRAPPER_DIR_FREE_CHAR_LENGTH  6
#define OT_DCF_WRAPPER_FILE_FREE_CHAR_LENGTH 5
#define OT_DCF_WRAPPER_FILE_EXTENSION_LENGTH 4

typedef TD_U8 OT_DCF_WRAPPER_INDEX;

typedef struct DCF_WRAPPER_OBJ_S {
    TD_U8 u8FileCnt;
    TD_CHAR aszFilePath[OT_DCF_WRAPPER_MAX_FILE_CNT_IN_OBJ][OT_DCF_WRAPPER_MAX_FILE_PATH_LENGTH];
} OT_DCF_WRAPPER_OBJ_S;

typedef struct DCF_WRAPPER_OBJ_LIST_S {
    TD_U32 u32ObjCnt;
    OT_DCF_WRAPPER_OBJ_S *apstObj;
} OT_DCF_WRAPPER_OBJ_LIST_S;

typedef struct DCF_WRAPPER_GRP_S {
    TD_U8 u8ObjTypIdx;  // index of object type set in OT_DCF_WRAPPER_NAMERULE_CFG_S
    TD_U16 u16Gnum;     // group number, and it will be invalid when the free char has no group number field
    TD_U16 u16ObjCnt;   // DCF object count in this group
} OT_DCF_WRAPPER_GRP_S;

typedef enum DCF_WRAPPER_SCAN_STATE_E {
    OT_DCF_WRAPPER_SCAN_STATE_LAST_DIR_DONE = 0x01,
    OT_DCF_WRAPPER_SCAN_STATE_FIRST_DIR_DONE = 0x02,
    OT_DCF_WRAPPER_SCAN_STATE_ALL_DIR_DONE = 0x03,
    OT_DCF_WRAPPER_SCAN_STATE_FAILURE = 0x04,
    OT_DCF_WRAPPER_SCAN_STATE_BUTT
} OT_DCF_WRAPPER_SCAN_STATE_E;

typedef struct DCF_WRAPPER_FILE_TYPE_S {
    TD_CHAR aszTypChar[OT_DCF_WRAPPER_FILE_FREE_CHAR_LENGTH];
    TD_CHAR aszExtension[OT_DCF_WRAPPER_FILE_EXTENSION_LENGTH];
} OT_DCF_WRAPPER_FILE_TYPE_S;

typedef struct DCF_WRAPPER_OBJ_TYPE_S {
    TD_U8 u8FileCnt;
    OT_DCF_WRAPPER_FILE_TYPE_S astFileTbl[OT_DCF_WRAPPER_MAX_FILE_CNT_IN_OBJ];
} OT_DCF_WRAPPER_OBJ_TYPE_S;

typedef struct DCF_WRAPPER_NAMERULE_CFG_S {
    TD_CHAR aszRoot[OT_DCF_WRAPPER_MAX_ROOT_PATH_LENGTH];
    TD_CHAR aszDirFreeChar[OT_DCF_WRAPPER_DIR_FREE_CHAR_LENGTH];
    TD_U8 u8ObjTypCnt;
    OT_DCF_WRAPPER_OBJ_TYPE_S astObjTypTbl[OT_DCF_WRAPPER_MAX_OBJ_TYPE_CNT];
} OT_DCF_WRAPPER_NAMERULE_CFG_S;

/**
*  Description  DCF scan event callback, s32ScanErrCode is error code of scan failure,
*  and only valid when enState is OT_DCF_WRAPPER_SCAN_STATE_FAILURE
*/
typedef TD_VOID (*SS_DCF_WRAPPER_ON_SCAN_EVENT_PFN)(OT_DCF_WRAPPER_INDEX iDCF,
    OT_DCF_WRAPPER_SCAN_STATE_E enState, TD_S32 s32ScanErrCode);

/**
*   Description  init DCF module.
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_Init(TD_VOID);

/**
*   Description  deinit DCF module.
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_DeInit(TD_VOID);

/**
*   Description  create a DCF instance. 4 DCF instances are supported.
*   @param[in] pfnScanEvent : SS_DCF_WRAPPER_ON_SCAN_EVENT_PFN: scan event callback func
*   @param[in] pstCfg : OT_DCF_WRAPPER_NAMERULE_CFG_S*: name rule configure
*   @param[out] piDCF : OT_DCF_WRAPPER_INDEX*: DCF instance index
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_Create(const SS_DCF_WRAPPER_ON_SCAN_EVENT_PFN pfnScanEvent,
    const OT_DCF_WRAPPER_NAMERULE_CFG_S *pstCfg, OT_DCF_WRAPPER_INDEX *piDCF);

/**
*   Description  destroy a DCF instance.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_Destroy(OT_DCF_WRAPPER_INDEX iDCF);

/**
*   Description  get first group.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[out] pstGrp : OT_DCF_WRAPPER_GRP_S*: DCF group
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetFirstGrp(OT_DCF_WRAPPER_INDEX iDCF, OT_DCF_WRAPPER_GRP_S *pstGrp);

/**
*   Description  get last group.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[out] pstGrp : OT_DCF_WRAPPER_GRP_S*: DCF group
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetLastGrp(OT_DCF_WRAPPER_INDEX iDCF, OT_DCF_WRAPPER_GRP_S *pstGrp);

/**
*   Description  get u32Interval th group after current group.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[in] u32Interval : TD_U32: the interval from current group
*   @param[out] pstGrp : OT_DCF_WRAPPER_GRP_S*: DCF group
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetNextGrp(OT_DCF_WRAPPER_INDEX iDCF, TD_U32 u32Interval, OT_DCF_WRAPPER_GRP_S *pstGrp);

/**
*   Description  get u32Interval th group before current group.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[in] u32Interval : TD_U32: the interval from current group
*   @param[out] pstGrp : OT_DCF_WRAPPER_GRP_S*: DCF group
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetPrevGrp(OT_DCF_WRAPPER_INDEX iDCF, TD_U32 u32Interval, OT_DCF_WRAPPER_GRP_S *pstGrp);

/**
*   Description  delete current group. Include notes in database and file entity in storage device.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_DelCurGrp(OT_DCF_WRAPPER_INDEX iDCF);

/**
*   Description  get total group count.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[out] pu32Cnt : TD_U32*: group count
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetTotalGrpCnt(OT_DCF_WRAPPER_INDEX iDCF, TD_U32 *pu32Cnt);

/**
*   Description  get group count of specified object type.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[in] u8ObjTypIndex : TD_U8: DCF object type index
*   @param[out] pu32Cnt : TD_U32*: group count
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetGrpCnt(OT_DCF_WRAPPER_INDEX iDCF, TD_U8 u8ObjTypIndex, TD_U32 *pu32Cnt);

/**
*   Description  get first object in current group.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[out] pstObj : OT_DCF_WRAPPER_OBJ_S*: DCF object
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetCurGrpFirstObj(OT_DCF_WRAPPER_INDEX iDCF, OT_DCF_WRAPPER_OBJ_S *pstObj);

/**
*   Description  get last object in current group.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[out] pstObj : OT_DCF_WRAPPER_OBJ_S*: DCF object
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetCurGrpLastObj(OT_DCF_WRAPPER_INDEX iDCF, OT_DCF_WRAPPER_OBJ_S *pstObj);

/**
*   Description  get next object from current object of current group.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[out] pstObj : OT_DCF_WRAPPER_OBJ_S*: DCF object
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetCurGrpNextObj(OT_DCF_WRAPPER_INDEX iDCF, OT_DCF_WRAPPER_OBJ_S *pstObj);

/**
*   Description  get prev object from current object of current group.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[out] pstObj : OT_DCF_WRAPPER_OBJ_S*: DCF object
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetCurGrpPrevObj(OT_DCF_WRAPPER_INDEX iDCF, OT_DCF_WRAPPER_OBJ_S *pstObj);

/**
*   Description  get next object list from the given object.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[in] pszMainFile : TD_CHAR*: main file of a DCF object, and it identifies the given object
*   @param[in] u32Cnt : TD_U32: count of object to be acquired
*   @param[out] pstObjList : OT_DCF_WRAPPER_OBJ_LIST_S*: DCF object list
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetNextObjList(OT_DCF_WRAPPER_INDEX iDCF, const TD_CHAR *pszMainFile, TD_U32 u32Cnt,
    OT_DCF_WRAPPER_OBJ_LIST_S *pstObjList);

/**
*   Description  get prev object list from the given object.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[in] pszMainFile : TD_CHAR*: main file of DCF object, and it identifies the given object
*   @param[in] u32Cnt : TD_U32: count of object to be acquired
*   @param[out] pstObjList : OT_DCF_WRAPPER_OBJ_LIST_S*: DCF object list
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetPrevObjList(OT_DCF_WRAPPER_INDEX iDCF, const TD_CHAR *pszMainFile, TD_U32 u32Cnt,
    OT_DCF_WRAPPER_OBJ_LIST_S *pstObjList);

/**
*   Description  add object to a DCF instance.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[in] pszMainFile : TD_CHAR*: main file of DCF object, and it identifies a unique object
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_AddObj(OT_DCF_WRAPPER_INDEX iDCF, const TD_CHAR *pszMainFile);

/**
*   Description  delete object from a DCF instance. Include notes in database and file entity in storage device.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[in] pszMainFile : TD_CHAR*: main file of DCF object, and it identifies a unique object
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_DelObj(OT_DCF_WRAPPER_INDEX iDCF, const TD_CHAR *pszMainFile);

/**
*   Description  get total object count.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[out] pu32Cnt : TD_U32*: object count
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetTotalObjCnt(OT_DCF_WRAPPER_INDEX iDCF, TD_U32 *pu32Cnt);

/**
*   Description  get object count of specified object type.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[in] u8ObjTypIndex : TD_U8: DCF object type index
*   @param[out] pu32Cnt : TD_U32*: object count
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetObjCnt(OT_DCF_WRAPPER_INDEX iDCF, TD_U8 u8ObjTypIndex, TD_U32 *pu32Cnt);

/**
*   Description  get file path list a new object.
*   @param[in] iDCF : OT_DCF_WRAPPER_INDEX: DCF instance index
*   @param[in] bNewGrp : TD_BOOL: whether to create a new grp
*   @param[in] u8ObjTypIndex : TD_U8: DCF object type index
*   @param[out] pstObj : TD_U32*: object file path list
*   @retval  on success, 0 is returned. On error, error code returned.
*/
TD_S32 SS_DCF_WRAPPER_GetNewFilePaths(OT_DCF_WRAPPER_INDEX iDCF, TD_BOOL bNewGrp, TD_U8 u8ObjTypIndex,
    OT_DCF_WRAPPER_OBJ_S *pstObj);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* __cplusplus */
#endif /* OT_DCF_WRAPPER_H */
