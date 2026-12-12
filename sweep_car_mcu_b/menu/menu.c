#include "menu.h"
#include "page_sensor.h"

/* 当前激活的菜单页面与绘制标志 */
static MenuPage_t current_page = PAGE_SENSOR_DASHBOARD;
static bool page_needs_redraw = true;

/**
 * @brief 菜单系统初始化
 */
void Menu_Init(void)
{
    current_page = PAGE_SENSOR_DASHBOARD;
    page_needs_redraw = true;
    Menu_SwitchPage(PAGE_SENSOR_DASHBOARD);
}

/**
 * @brief 页面切换状态机
 * @param new_page 目标页面枚举
 */
void Menu_SwitchPage(MenuPage_t new_page)
{
    if (new_page >= PAGE_MAX) {
        new_page = (MenuPage_t)0;
    }

    if (current_page != new_page || page_needs_redraw) {
        // 1. 退出前一个页面
        switch (current_page) {
            case PAGE_SENSOR_DASHBOARD:
                PageSensor_Exit();
                break;
            default:
                break;
        }

        // 2. 更新状态
        current_page = new_page;

        // 3. 进入新页面，绘制静态框架背景
        switch (current_page) {
            case PAGE_SENSOR_DASHBOARD:
                PageSensor_Enter();
                break;
            default:
                break;
        }

        page_needs_redraw = false;
    }
}

/**
 * @brief 切换至下一页面 (支持循环翻页)
 */
void Menu_NextPage(void)
{
    MenuPage_t next = (MenuPage_t)((current_page + 1) % PAGE_MAX);
    Menu_SwitchPage(next);
}

/**
 * @brief 切换至上一页面
 */
void Menu_PrevPage(void)
{
    MenuPage_t prev = (current_page == 0) ? (MenuPage_t)(PAGE_MAX - 1) : (MenuPage_t)(current_page - 1);
    Menu_SwitchPage(prev);
}

/**
 * @brief 按键事件处理调度接口 (供后续外部按键驱动调用)
 * @param key 按键键值
 */
void Menu_ProcessKey(MenuKey_t key)
{
    switch (key) {
        case MENU_KEY_NEXT:
            Menu_NextPage();
            break;
        case MENU_KEY_PREV:
            Menu_PrevPage();
            break;
        default:
            break;
    }
}

/**
 * @brief 周期性调用数据更新 (将数据分发给当前活跃页面)
 * @param data 菜单数据指针
 */
void Menu_Update(const MenuData_t *data)
{
    if (page_needs_redraw) {
        Menu_SwitchPage(current_page);
    }

    switch (current_page) {
        case PAGE_SENSOR_DASHBOARD:
            PageSensor_Update(data);
            break;
        default:
            break;
    }
}

/**
 * @brief 获取当前处于显示状态的页面枚举
 */
MenuPage_t Menu_GetCurrentPage(void)
{
    return current_page;
}
