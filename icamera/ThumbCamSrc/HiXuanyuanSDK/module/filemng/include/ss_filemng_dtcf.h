/*
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2023. All rights reserved.
 * Description: DTCF file manager struct and interface
 * Author: Software Develop Team
 * Create: 2017-12-14
 */

#ifndef SS_FILEMNG_DTCF_H
#define SS_FILEMNG_DTCF_H

#include "ss_dtcf.h"
#include "ot_filemng_comm.h"

#ifdef __cplusplus
#if __cplusplus
extern "C" {
#endif
#endif /* End of #ifdef __cplusplus */

#define OT_FILEMNG_DTCF_MAX_PHOTO_DIR 2
#define OT_FILEMNG_DTCF_FILE_AMOUNT_MAX 10240

/* struct define */
/* DTCF configuration */
typedef struct {
    td_u32 preAllocCnt[OT_FILEMNG_DTCF_MAX_PHOTO_DIR];  /* pre allocate file count */
    td_u32 preAllocUnit[OT_FILEMNG_DTCF_MAX_PHOTO_DIR]; /* pre allocate file size ,suggest 2M, unit:byte */
    td_u8 sharePercent;                                 /* 0:share 1~100:movie space ratio;eg.80 */
    td_u32 warningStage;                                /* unit:MB;
                            filemanager will publish a warning when the remaining space is less than warningStage */
    td_u32 guaranteedStage;                             /* unit:MB;guaranteedStage should NOT be less than warningStage;
                               the loop coverage is disable when guaranteedStage is 0 */
    td_char rootDir[OT_APPCOMM_MAX_PATH_LEN];           /* file manager top directory name in mount path. eg."SSCAM" */
    td_char dirNames[DTCF_DIR_BUTT][OT_DIR_LEN_MAX];
} OT_FILEMNG_DtcfCfg;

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
 * @param[in] dtcfCfg:file manager DCF configuration.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_Init(const OT_FILEMNG_CommCfg *cfg, const OT_FILEMNG_DtcfCfg *dtcfCfg);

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
 * @brief    move a file object from norm directory to emr directory.
 * @param[in] filePath:the source file absolute path.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_RenameEmrFile(const td_char *filePath);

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
 * @brief    create new file name to DTCF.
 * @param[in] type:file type
 * @param[in] dir:dir type,range:[0,DTCF_DIR_BUTT)
 * @param[in] preAlloc:is pre alloc file or not
 * @param[out] filename:new file object name.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_GenerateFileName(OT_DTCF_FILE_TYPE_E type, OT_DTCF_DIR_E dir, td_bool preAlloc,
    OT_FILEMNG_FileObjNames *filename);
/*
 * @brief    repair the damaged files.
 * @return 0 success,non-zero error code.
 * @exception    call this function after SS_FILEMNG_SetDiskState(TRUE).
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_Repair(td_void);
/*
 * @brief    set the search scope
 * @param[in] dirs[DTCF_DIR_BUTT]:directory collection to search
 * @param[in] dirCount:directory collection count
 * @param[out] fileObjCnt:file object count in the selected directorys
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_SetSearchScope(OT_DTCF_DIR_E dirs[DTCF_DIR_BUTT], td_u32 dirCount, td_u32 *fileObjCnt);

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
 * @brief    get the file information by file index.
 * @param[in] fileIdx:the file absolute index,range[0,FileObjCnt).
 * @param[out] filePath:the file name.
 * @param[in] length:the file path length.
 * @return 0 success,non-zero error code.
 * @exception    None
 * @author    Software Develop Team
 * @date      2017/12/12
 */
td_s32 SS_FILEMNG_GetFileByIndex(td_u32 fileIdx, td_char *filePath, td_u32 length);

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

#endif /* End of SS_FILEMNG_DTCF_H */
