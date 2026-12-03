#! /bin/sh
#---------------------------------------------------------------------------
#          FILE: build.sh
#         USAGE: ./build.sh p3mu a|d|c
#        AUTHOR: zhouxx ()
#      REVISION: 1.1  适配 ThumbCamSrc 新目录结构
#---------------------------------------------------------------------------
#
#  源码全部位于 ThumbCamSrc 下（每个目录一个模块），构建流程：
#    1) make release  —— 各模块编译为静态库，安装到 lib_Hi3516CV608-static/P3MU/
#    2) make link     —— 顶层 makefile 汇聚全部静态库 + 基线库，链接出 xrscam
#    3) make install  —— xrscam 安装到 framework/P3MU/partition/app/bin/
#
#  参数用法（沿用旧脚本习惯）：
#    ./build.sh p3mu a   All    全量：clean + 编全部模块库 + 链接 + 安装
#    ./build.sh p3mu d   Develop 增量：编模块库 + 链接 + 安装（不 clean）
#    ./build.sh p3mu c   Clean  清理全部模块与链接产物
#
#  环境变量 C 可替换 make 命令（调试用，如 C="make -n"）
#---------------------------------------------------------------------------

usage="USAGE: [C=make] ./build.sh p3mu a|d|c  (All|Develop|Clean)"
xt_ret() {
    [ "${1}" = "0" ] && return 0
    printf "\033[1;31m ${BASH_SOURCE[1]##*/}%-6s %s \033[0m\n" "|${BASH_LINENO[0]}|" "${@:2}"
    return 1
}

fn_main()
{
    CWD=${PWD}
    M=${C:-make}

    case $1 in
    p3mu)
        DEV_NUM=P3MU
        ;;
    *)
        echo "${usage}"; exit ;;
    esac

    cd $CWD

    case $2 in
    a)  # 全量：清理 + 编模块库 + 链接 + 安装
        ${M} clean PRODUCT_TYPE=${DEV_NUM}
        ${M} release PRODUCT_TYPE=${DEV_NUM}
        xt_ret $? "make libs Failed" || return $?
        ${M} install PRODUCT_TYPE=${DEV_NUM}
        xt_ret $? "make xrscam Failed" || return $?
        ;;
    d)  # 增量：编模块库 + 链接 + 安装（不清理）
        ${M} release PRODUCT_TYPE=${DEV_NUM}
        xt_ret $? "make libs Failed" || return $?
        ${M} install PRODUCT_TYPE=${DEV_NUM}
        xt_ret $? "make xrscam Failed" || return $?
        ;;
    c)  # 清理
        ${M} clean PRODUCT_TYPE=${DEV_NUM}
        ;;
    *)
        echo "${usage}"; exit ;;
    esac
}

fn_main $@
