#ifndef __GLOBAL_FILEPATH_H__
#define __GLOBAL_FILEPATH_H__

/* 设备能力文件 */
#define XML_CFG_PATH "/mnt/app/device/capacity"
#define CAPACITY_FILE_PATH "/mnt/app/device/capacity/Capacity.xml"
#define PTZ_CAP_FILE_PATH "/tmp/app/device/capacity/PTZCap.xml"
#define CUSTOM_DEVICE_CAP_FILE "/tmp/app/device/capacity/DeviceCap.xml"

/* 网络模块 */
#define UDHCPD_CONFIG_FILE "/mnt/mtd/config/udhcpd/udhcpd.conf"
/*!< resolv.conf信息 */
#define RESOLV_CONF "/etc/resolv.conf"
#define RESOLV_REAL_CONF "/mnt/mtd/etc/resolv.conf"
/*!< resolv_wlan.conf信息 */
#define RESOLV_WLAN_CONF "/mnt/mtd/etc/resolv_wlan.conf"
/*!< resolv_wlan.conf信息 */
#define RESOLV_ETH0_CONF "/mnt/mtd/etc/resolv_eth0.conf"

//产测标识文件(工厂模式=产测模式)
#define PRODUCTTEST_FILE "/tmp/app/disk/mmcblk0p1/output/ProductTest"
#define PRODUCTTEST_WIFI_FILE "/tmp/app/disk/mmcblk0p1/SdTypeNetCfg.ini"

/*!< 默认配置文件路径，一般用于恢复默认配置 */
#define IDVR_DEFAULT_CONFIG_FILE_PATH "/mnt/mtd/config/Edvr.default"
#define IDVR_DEFAULT_CONFIG_2_FILE_PATH "/mnt/app/data/config/config/Edvr.default"
/*!< 当前正在使用的配置文件路径 */
#define IDVR_CURRENT_CONFIG_FILE_PATH "/mnt/mtd/config/Edvr.cfg"
/*!< 当前正在使用的配置文件的备份 */
#define IDVR_BACKUP_CONFIG_FILE_PATH "/mnt/mtd/config/Edvr.cfg-bak"
#define IDVR_RECOVER_CONTROL_CONFIG_FILE_PATH "/mnt/mtd/config/Edvr.flag"
/*!< custominfo.ini信息 */
#define CUSTOM_INFO "/mnt/app/custom/info/custominfo.ini"
/*!< customcfg.ini信息 */
#define CUSTOM_CONFIG_FILE "/mnt/mtd/config/customcfg.ini"

/*!< 版本信息文件 */
#define IDVR_VERSION_CONFIG_FILE_PATH "/mnt/app/device/DeviceVersion.ini"

/*!< 配置升级文件 > */
#define UPDATE_CFG_FILE "/mnt/mtd/config/update.cfg"
#define UPDATEFLAG_CFG_FILE "/mnt/mtd/config/update.flag"
#define UPDATE_CREATE_STATUS "/tmp/.update_create"

/* 重启标志文件 */
#define NEED_REBOOT_FLAG "/tmp/.NeedRebootFlag"

#endif
