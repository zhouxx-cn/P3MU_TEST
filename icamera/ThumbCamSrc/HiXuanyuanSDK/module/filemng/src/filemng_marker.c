/**
 * Copyright (c) Shenshu Technologies Co., Ltd. 2017-2026. All rights reserved.
 * Description: file manager marker function.
 * Author: Software Develop Team
 * Create: 2017-12-14

 */
#include <string.h>
#include <errno.h>
#include "ss_appcomm_util.h"
#include "filemng_common.h"
#include "filemng_marker.h"


#define FILEMNG_MARKER_FAVORITES ".Favorites/" /**<This directory will save the marked files */
#define OT_DTCF_FAVORITES_DIR_MODE    (0750)

static td_char g_topDir[OT_APPCOMM_MAX_PATH_LEN];
static td_char g_favorites[OT_APPCOMM_MAX_PATH_LEN];

td_s32 FILEMNG_MARKER_Init(const td_char *topDirName)
{
    td_s32 ret = 0;
    snprintf_truncated_s(g_topDir, OT_APPCOMM_MAX_PATH_LEN, "%s", topDirName);
    ret = sprintf_s(g_favorites, OT_APPCOMM_MAX_PATH_LEN, "%s%s", topDirName, FILEMNG_MARKER_FAVORITES);
    if (ret <= 0) {
        MLOGE("sprintf_s topDirName and favoritesName fail, ret:%d\n", ret);
        return OT_FILEMNG_EINTER;
    }
    ret = SS_PathIsDirectory(g_favorites);
    if (ret == 1) {
        FILEMNG_HideDir(g_favorites, TD_TRUE);
        return TD_SUCCESS;
    } else if (ret == -1) {
        ret = SS_Mkdir(g_favorites, OT_DTCF_FAVORITES_DIR_MODE);
        if (ret != TD_SUCCESS) {
            return OT_FILEMNG_EINTER;
        }
        FILEMNG_HideDir(g_favorites, TD_TRUE);
        return TD_SUCCESS;
    } else {
        return OT_FILEMNG_EINTER;
    }
}

td_s32 FILEMNG_MARKER_SetFlag(const td_char *fileName, td_u8 flag)
{
    td_s32 ret = 0;
    td_char szFavFile[OT_APPCOMM_MAX_PATH_LEN];
    td_char *pstr = (td_char *)fileName + strnlen(g_topDir, OT_APPCOMM_MAX_PATH_LEN);
    ret = sprintf_s(szFavFile, OT_APPCOMM_MAX_PATH_LEN,
                    "%s%s%s", g_topDir, FILEMNG_MARKER_FAVORITES, pstr);
    if (ret <= 0) {
        MLOGE("sprintf_s topdir.favorites.ptr fail, ret:%d\n", ret);
        return OT_FILEMNG_EINTER;
    }
    ret = SS_PathIsDirectory(szFavFile);
    if (ret == -1) {
        ret = SS_Mkdir(szFavFile, OT_DTCF_FAVORITES_DIR_MODE);
        if (ret != TD_SUCCESS) {
            return OT_FILEMNG_EINTER;
        }
        ret = SS_Rmdir(szFavFile);
        if (ret != TD_SUCCESS) {
            return OT_FILEMNG_EINTER;
        }
    } else if (ret == 1) {
        return OT_FILEMNG_EEXIST;
    }
    td_char path[PATH_MAX] = {0};
    if (SS_RealPath((const td_char *)szFavFile, path, PATH_MAX, TD_FALSE) == TD_NULL) {
        MLOGE("SS_RealPath %s fail\n", szFavFile);
        return TD_FAILURE;
    }
    FILE *fp = fopen(path, "wb");
    if (NULL != fp) {
        if (fwrite(&flag, 1, 1, fp) == 1) {
            ret = fclose(fp);
            fp = TD_NULL;
            OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "fclose");
            return TD_SUCCESS;
        }
        ret = fclose(fp);
        fp = TD_NULL;
        OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "fclose");
    }

    MLOGE("MARKER_SetFlag Fail:%s\n", strerror(errno));
    return OT_FILEMNG_EINTER;
}

td_s32 FILEMNG_MARKER_GetFlag(const td_char *fileName, td_u8 *flag)
{
    *flag = 0;
    td_char szFavFile[OT_APPCOMM_MAX_PATH_LEN];
    td_char *pstr = (td_char *)fileName + strnlen(g_topDir, OT_APPCOMM_MAX_PATH_LEN);
    td_s32 ret = sprintf_s(szFavFile, OT_APPCOMM_MAX_PATH_LEN,
                           "%s%s%s", g_topDir, FILEMNG_MARKER_FAVORITES, pstr);
    if (ret <= 0) {
        MLOGE("sprintf_s topdir.favorites.ptr fail, ret:%d\n", ret);
        return OT_FILEMNG_EINTER;
    }
    td_char path[PATH_MAX] = {0};
    if (SS_RealPath((const td_char *)szFavFile, path, PATH_MAX, TD_TRUE) == TD_NULL) {
        MLOGE("SS_RealPath %s fail\n", szFavFile);
        return TD_FAILURE;
    }
    FILE *fp = fopen(path, "rb");
    if (fp == TD_NULL) {
        MLOGE("fopen[%s] Error:%d\n", path, errno);
        return OT_FILEMNG_EINTER;
    }
    if (fread(flag, 1, 1, fp) != (size_t)1) {
        MLOGE("fread flag error, errno:%d\n", errno);
        ret = fclose(fp);
        fp = TD_NULL;
        OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "fclose");
        return OT_FILEMNG_EINTER;
    }
    ret = fclose(fp);
    fp = TD_NULL;
    OT_APPCOMM_LOG_AND_RETURN_IF_FAIL(ret, ret, "fclose");
    return TD_SUCCESS;
}

td_s32 FILEMNG_MARKER_CleanFlag(const td_char *fileName)
{
    td_char szFavFile[OT_APPCOMM_MAX_PATH_LEN];
    td_char *pstr = (td_char *)fileName + strnlen(g_topDir, OT_APPCOMM_MAX_PATH_LEN);
    td_s32 ret = sprintf_s(szFavFile, OT_APPCOMM_MAX_PATH_LEN,
                           "%s%s%s", g_topDir, FILEMNG_MARKER_FAVORITES, pstr);
    if (ret <= 0) {
        MLOGE("sprintf_s topdir.favorites.ptr fail, ret:%d\n", ret);
        return OT_FILEMNG_EINTER;
    }
    ret = SS_PathIsDirectory(szFavFile);
    if (ret == 0) {
        if (remove(szFavFile) != 0) {
            MLOGE("remove file failed: %s, errno: %d\n", szFavFile, ret);
            return ret;
        }
    }
    return TD_SUCCESS;
}