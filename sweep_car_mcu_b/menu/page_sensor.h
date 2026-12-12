#ifndef __PAGE_SENSOR_H
#define __PAGE_SENSOR_H

#include "menu.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief 进入传感器仪表盘页：全屏只清屏并绘制一次静态框架与标题（防止动态刷新闪烁）
 */
void PageSensor_Enter(void);

/**
 * @brief 增量刷新传感器仪表盘数据（16字符定长局部覆盖，无闪烁）
 * @param data 传感器数据指针
 */
void PageSensor_Update(const MenuData_t *data);

/**
 * @brief 退出传感器仪表盘页面（清理/释放资源）
 */
void PageSensor_Exit(void);

#ifdef __cplusplus
}
#endif

#endif /* __PAGE_SENSOR_H */
