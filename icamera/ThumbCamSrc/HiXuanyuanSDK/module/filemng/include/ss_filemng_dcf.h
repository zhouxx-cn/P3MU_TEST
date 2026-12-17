/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: DCF file manager struct and interface
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#ifndef SS_FILEMNG_DCF_H
#define SS_FILEMNG_DCF_H

#include "ss_dcf_wrapper.h"
#include "ot_filemng_comm.h"

#define OT_FILEMNG_MAX_DCFOBJ_TYPECNT 16
#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

/* struct define */
/* DCF file object configuration */
typedef struct {
    OT_FILEMNG_FileType type;                                   /* type of the basic file in object */
    td_u8 fileCnt;                                              /* file count in object */
    td_char fileFreeChar[OT_DCF_WRAPPER_FILE_FREE_CHAR_LENGTH]; /* file name free characters */
    /* file name extensions list */
    td_char extension[OT_DCF_WRAPPER_MAX_FILE_CNT_IN_OBJ][OT_DCF_WRAPPER_FILE_EXTENSION_LENGTH];
    td_bool isNeedRepair[OT_DCF_WRAPPER_MAX_FILE_CNT_IN_OBJ]; /* file need repair or not */
} OT_FILEMNG_DcfObjCfg;

/* DCF configuration */
typedef struct {
    td_u32 warningStage;                                             /* the stage of space full warning,unit:MB */
    td_u8 objTypeCnt;                                                /* DCF file object type count. eg.9 */
    td_char dirFreeChar[OT_DCF_WRAPPER_DIR_FREE_CHAR_LENGTH];        /* directory name free characterseg."HSCAM" */
    OT_FILEMNG_DcfObjCfg objCfgTbl[OT_DCF_WRAPPER_MAX_OBJ_TYPE_CNT]; /* DCF file object configuration table. eg.
    {
        {OT_FILEMNG_FILE_TYPE_RECORD,3,"NORM",{"MP4","LRV","THM"},{1,1,0}},
        {OT_FILEMNG_FILE_TYPE_RECORD,3,"SLOW",{"MP4","LRV","THM"},{1,1,0}},
        {OT_FILEMNG_FILE_TYPE_RECORD,3,"L",{"MP4","LRV","THM"},{1,1,0}},
        {OT_FILEMNG_FILE_TYPE_RECORD,3,"LPSE",{"MP4","LRV","THM"},{1,1,0}},
        {OT_FILEMNG_FILE_TYPE_PHOTO,2,"SING",{"JPG","DNG"},{0,0}},
        {OT_FILEMNG_FILE_TYPE_PHOTO,2,"DLAY",{"JPG","DNG"},{0,0}},
        {OT_FILEMNG_FILE_TYPE_PHOTO,1,"B",{"JPG"},{0}},
        {OT_FILEMNG_FILE_TYPE_PHOTO,1,"C",{"JPG"},{0}},
        {OT_FILEMNG_FILE_TYPE_PHOTO,1,"L",{"JPG"},{0}},
    }
 */
} OT_FILEMNG_DcfCfg;

typedef enum {
    OT_OBJ_TYPE_NORM_REC = 0,
    OT_OBJ_TYPE_LPSE_REC,
    OT_OBJ_TYPE_SLOW_REC,
    OT_OBJ_TYPE_SINGLE_PHOTO,
    OT_OBJ_TYPE_LPSE_PHOTO,
    OT_OBJ_TYPE_BURST_PHOTO,
    OT_OBJ_TYPE_SINGLE_DNG,
    OT_OBJ_TYPE_SINGLE_JPGDNG,
    OT_OBJ_TYPE_BUTT
} OT_FILEMNG_DcfObjType;


/* callback function for search group */
typedef td_s32 (*OT_FILEMNG_SearchGroupFunc)(const OT_DCF_WRAPPER_GRP_S *grp, td_void *userData);

/* callback function for search file object */
typedef td_s32 (*OT_FILEMNG_SearchFileObjFunc)(const OT_FILEMNG_FileObj *fileObjInfo, td_void *userData);

/* function interface */
/*
 * @brief    register filemng event.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/29
 */
td_s32 SS_FILEMNG_RegisterEvent(td_void);

/*
 * @brief    init file manager.
 * @param[in] cfg:file manager comm configuration.
 * @param[in] dcfCfg:file manager DCF configuration.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_Init(const OT_FILEMNG_CommCfg *cfg, const OT_FILEMNG_DcfCfg *dcfCfg);

/*
 * @brief    deinit file manager.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_Deinit(td_void);

/*
 * @brief    call this function to set the disk state.
 * @param[in] available:disk state.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_SetDiskState(td_bool available);

/*
 * @brief    call this function to check the disk space.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_CheckDiskSpace(td_void);

/*
 * @brief    add a file to the file manager.
 * @param[in] filePath:the file absolute path.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_AddFile(const td_char *filePath);

/*
 * @brief    remove a file from the file manager.
 * @param[in] filePath:the file absolute path.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_RemoveFile(const td_char *filePath);

/*
 * @brief    mark a file with a symbol.
 * @param[in] filePath:the file absolute path.
 * @param[in] flag:the flag marked to the file.range:[0,255],0 unmark,1-255 special flag.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_MarkFile(const td_char *filePath, td_u8 flag);

/*
 * @brief    create new file name to DCF.
 * @param[in] objCfgIdx:the object index according to the order in struct OT_APP_DCF_OBJ_CFG_S,range:[0,u8ObjTypeCnt].
 * @param[in] isNewGrp:is a new group or not.
 * @param[out] filename:new file object name.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_GenerateFileName(td_u8 objCfgIdx, td_bool isNewGrp, OT_FILEMNG_FileObjNames *filename);

/*
 * @brief    repair the damaged files.
 * @return 0 success,non-zero error code.
 * @exception    call this function after SS_FILEMNG_SetDiskState(TD_TRUE).
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_Repair(td_void);

/*
 * @brief    search groups forward from the final group.
 * @param[in] start:start position,0 means the final group.
 * @param[in] grpNum:the number of groups to search.
 * @param[in] srchGrpCB:the callback function for search group.
 * @param[in] userData:user data pointer.
 * @return 0 success,non-zero error code.
 * @exception    call this function after SS_FILEMNG_SetDiskState(TD_TRUE)
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_SrchGrpsFwd(td_u32 start, td_u32 grpNum, OT_FILEMNG_SearchGroupFunc srchGrpCB, td_void *userData);

/*
 * @brief    search groups backward from the first group.
 * @param[in] start:start position,0 means the first group.
 * @param[in] grpNum:the number of groups to search.
 * @param[in] srchGrpCB:the callback function for search group.
 * @param[in] userData:user data pointer.
 * @return 0 success,non-zero error code.
 * @exception    call this function after SS_FILEMNG_SetDiskState(TD_TRUE)
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_SrchGrpsBwd(td_u32 start, td_u32 grpNum, OT_FILEMNG_SearchGroupFunc srchGrpCB, td_void *userData);

/*
 * @brief    search file objects forward from the final file object.
 * @param[in] start:start position,0 means the final file object.
 * @param[in] fileObjNum:the number of file objects to search.
 * @param[in] srchFileObjCB:the callback function for search file object.
 * @param[in] userData:user data pointer.
 * @return 0 success,non-zero error code.
 * @exception    call this function after SS_FILEMNG_SetDiskState(TD_TRUE)
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_SrchFileObjsFwd(td_u32 start, td_u32 fileObjNum, OT_FILEMNG_SearchFileObjFunc srchFileObjCB,
    td_void *userData);

/*
 * @brief    search file objects backward from the first file object.
 * @param[in] start:start position,0 means the first file object.
 * @param[in] fileObjNum:the number of file objects to search.
 * @param[in] srchFileObjCB:the callback function for search file object.
 * @param[in] userData:user data pointer.
 * @return 0 success,non-zero error code.
 * @exception    call this function after SS_FILEMNG_SetDiskState(TD_TRUE)
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_SrchFileObjsBwd(td_u32 start, td_u32 fileObjNum, OT_FILEMNG_SearchFileObjFunc srchFileObjCB,
    td_void *userData);

/*
 * @brief    delete groups forward from the final group.
 * @param[in] start:start position,0 means the final group.
 * @param[in] grpNum:the number of groups to delete.
 * @return 0 success,non-zero error code.
 * @exception    call this function after SS_FILEMNG_SetDiskState(TD_TRUE)
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_DelGrpsFwd(td_u32 start, td_u32 grpNum);

/*
 * @brief   delete groups backward from the first group.
 * @param[in] start:start position,0 means the first group.
 * @param[in] grpNum:the number of groups to delete.
 * @return 0 success,non-zero error code.
 * @exception    call this function after SS_FILEMNG_SetDiskState(TD_TRUE)
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_DelGrpsBwd(td_u32 start, td_u32 grpNum);

/*
 * @brief    get the file object filenames from current group.
 * @param[in] fileIdx: file object index in group,range:[0,u16ObjCnt).
 * @param[out] fileNames:the file object filenames.
 * @return 0 success,non-zero error code.
 * @exception    call this function in OT_FILEMNG_SearchGroupFunc.
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_GetObjFilenames(td_u32 fileIdx, OT_FILEMNG_FileObjNames *fileNames);

/*
 * @brief    get the total group count.
 * @param[out] grpCnt:the total group count.
 * @return 0 success,non-zero error code.
 * @exception    call this function after OT_EVENT_FILEMNG_SCAN_COMPLETED published
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_GetGrpCnt(td_u32 *grpCnt);

/*
 * @brief    get the specified file object count.
 * @param[in] type:specified type,OT_FILEMNG_FILE_TYPE_BUTT means all type.
 * @param[out] fileObjCnt:the specified file object count.
 * @return 0 success,non-zero error code.
 * @exception    call this function after OT_EVENT_FILEMNG_SCAN_COMPLETED published
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_GetFileObjCnt(OT_FILEMNG_FileType type, td_u32 *fileObjCnt);

/*
 * @brief    get the file information by file name.
 * @param[in] filePath:the file absolute path.
 * @param[out] fileInfo:the file information.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_GetFileInfoByName(const td_char *filePath, OT_FILEMNG_FileInfo *fileInfo);

#ifdef __cplusplus
#if __cplusplus
}
#endif
#endif /* End of #ifdef __cplusplus */

#endif /* End of SS_FILEMNG_DCF_H */
