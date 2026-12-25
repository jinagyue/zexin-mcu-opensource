#include "threshold_setting.h"
#include "OLED.h"
#include "Key.h"
#include <string.h>

// ===================== Flash 存储物理格式映射 =====================
// Flash按顺序存储以下数据（全部以32位Word为单位）：
// | MAGIC 校验码 (4字节) | 阈值参数总数量 (4字节) | 参数[0]当前值 (4字节) | 参数[1]当前值 (4字节) | ... |
// 总占用 Flash 空间 = (2 + 阈值总数量) * 4 个字节

// ================== 模块内部全局变量 ==================
static ThresholdItemConfig *g_items = NULL;                    ///< 指向外部传入的阈值配置数组
static int g_current_values[THRESHOLD_MAX_ITEMS];              ///< 在 RAM 中缓存的当前所有阈值数值
static uint8_t g_item_count = 0;                               ///< 实际生效的阈值参数总数
static ThresholdSettingMode g_mode = THRESHOLD_SETTING_NORMAL; ///< 状态机：当前模块工作模式
static uint8_t g_current_index = 0;                            ///< 状态机：当前 UI 选中的数组索引
static int g_adjust_value = 0;                                 ///< 状态机：缓存按键触发的增减意图（1代表加, -1代表减）

// ================== Flash 底层读写实现 ==================

/**
 * @brief 屏蔽底层差异的 Flash 擦除封装函数
 * @param addr 目标 Flash 的起始地址
 * @return HAL 库的状态返回值
 * @details 根据不同的MCU系列（STM32F1/F4）采用不同的擦除方式
 */
static HAL_StatusTypeDef Flash_EraseStorage(uint32_t addr)
{
    FLASH_EraseInitTypeDef erase;
    uint32_t erase_error = 0;

#if defined(STM32F4) || defined(STM32F401xE) || defined(STM32F405xx) || defined(STM32F407xx)
    // STM32F4：按扇区(Sector)擦除
    erase.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase.Sector = THRESHOLD_FLASH_SECTOR;      // 目标扇区号
    erase.NbSectors = 1;                        // 仅擦除 1 个扇区
    erase.VoltageRange = FLASH_VOLTAGE_RANGE_3; // 擦除电压范围：标准 3.3V 供电环境下必须选择 RANGE_3 (支持 Word 32位并行写入)
#else
    // STM32F1 / GD32F1：按页(Page)擦除
    erase.TypeErase = FLASH_TYPEERASE_PAGES;
    erase.PageAddress = addr; // F1 依靠绝对物理地址定位目标页
    erase.NbPages = 1;        // 仅擦除 1 页
#endif

    return HAL_FLASHEx_Erase(&erase, &erase_error);
}

/**
 * @brief 将阈值参数保存到Flash存储器
 * @return 0: 保存成功, -1: 保存失败
 * @details 保存MAGIC校验码、参数数量和所有阈值数据到Flash
 */
int ThresholdSetting_SaveToFlash(void)
{
    uint32_t addr = THRESHOLD_FLASH_ADDR;
    HAL_StatusTypeDef status;

    // 1. 解锁 Flash 控制寄存器以允许写入
    HAL_FLASH_Unlock();

    // 2. 擦除目标区域（写入前必须擦除，将物理位从 0 恢复到 1）
    status = Flash_EraseStorage(addr);
    if (status != HAL_OK)
    {
        HAL_FLASH_Lock();
        return -1; // 擦除失败，终止保存操作
    }

    // 3. 写入 MAGIC 校验码，作为数据合法的标志
    uint32_t magic = THRESHOLD_FLASH_MAGIC;
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, magic);
    addr += 4; // 地址偏移 4 个字节 (32位)

    // 4. 写入参数总数，防止后续修改代码增加/减少阈值项时读取错位
    HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, (uint32_t)g_item_count);
    addr += 4;

    // 5. 循环遍历写入所有阈值的当前值
    for (uint8_t i = 0; i < g_item_count; i++)
    {
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, (uint32_t)g_current_values[i]);
        addr += 4;
    }

    // 6. 重新锁定 Flash，保护数据安全
    HAL_FLASH_Lock();
    return 0;
}

/**
 * @brief 从Flash存储器加载阈值参数
 * @return 0: 加载成功, 1: 加载失败（使用默认值）
 * @details 验证MAGIC校验码和参数数量，然后读取所有阈值数据
 */
int ThresholdSetting_LoadFromFlash(void)
{
    uint32_t addr = THRESHOLD_FLASH_ADDR;

    // 1. 读取并校验 MAGIC 码
    uint32_t magic = *(__IO uint32_t *)addr;
    if (magic != THRESHOLD_FLASH_MAGIC)
        return 1; // 校验失败（可能是第一次烧录或者数据损坏），放弃加载

    addr += 4;

    // 2. 校验保存的参数总数是否与当前代码配置一致
    uint32_t count = *(__IO uint32_t *)addr;
    if (count != g_item_count)
        return 1; // 数量不匹配（可能修改了阈值配置数组），放弃加载，使用默认值

    addr += 4;

    // 3. 读取所有阈值数据
    for (uint8_t i = 0; i < g_item_count; i++)
    {
        g_current_values[i] = (int)(*(__IO uint32_t *)addr);
        addr += 4;
    }

    return 0; // 加载成功
}

// ================== 核心约束逻辑 ==================

/**
 * @brief 阈值限幅与关联互锁引擎
 * @param index 需要被检查和限幅的阈值数组索引
 * @note 此函数确保用户无法设置超出物理范围的值，也无法让“下限报警值”大于“上限报警值”。
 */
static void clamp_threshold_value(uint8_t index)
{
    if (index >= g_item_count)
        return;

    // 步骤一：基础的物理极值范围限制 (由 min_value 和 max_value 决定)
    if (g_current_values[index] < g_items[index].min_value)
    {
        g_current_values[index] = g_items[index].min_value;
    }
    else if (g_current_values[index] > g_items[index].max_value)
    {
        g_current_values[index] = g_items[index].max_value;
    }

    // 步骤二：高低阈值联动防冲突逻辑处理
    int8_t linked_idx = g_items[index].link_index;

    // 如果 link_index >= 0，说明这个阈值与另一个阈值存在约束关系
    if (linked_idx >= 0 && linked_idx < g_item_count)
    {
        if (g_items[index].is_upper)
        {
            // 如果当前正在调节的是“上限值”，它被强制要求【必须大于等于】对应的“下限值”
            if (g_current_values[index] < g_current_values[linked_idx])
            {
                g_current_values[index] = g_current_values[linked_idx];
            }
        }
        else
        {
            // 如果当前正在调节的是“下限值”，它被强制要求【必须小于等于】对应的“上限值”
            if (g_current_values[index] > g_current_values[linked_idx])
            {
                g_current_values[index] = g_current_values[linked_idx];
            }
        }
    }
}

/**
 * @brief 对当前处于焦点状态的阈值执行约束检查
 */
static void update_thresholds(void)
{
    if (g_current_index >= g_item_count)
        return;

    clamp_threshold_value(g_current_index);
}

// ================== 状态机控制与 UI 交互实现 ==================

void ThresholdSetting_Init(ThresholdItemConfig *config, uint8_t count)
{
    g_items = config;
    g_item_count = (count > THRESHOLD_MAX_ITEMS) ? THRESHOLD_MAX_ITEMS : count;

    // 1. 初始化 RAM 数组为用户设定的默认值
    for (uint8_t i = 0; i < g_item_count; i++)
    {
        g_current_values[i] = config[i].default_value;
    }

    // 2. 尝试从 Flash 恢复历史数据。若恢复成功，RAM 中的默认值将被覆盖
    ThresholdSetting_LoadFromFlash();

    // 3. 初始化状态机参数
    g_mode = THRESHOLD_SETTING_NORMAL;
    g_current_index = 0;
    g_adjust_value = 0;
}

void ThresholdSetting_Enter(void)
{
    if (g_item_count == 0)
        return; // 若未配置任何阈值，拒绝进入设置模式

    // 进入设置后的第一层是“浏览模式”：
    // 先选中某个参数项，再进一步进入该参数的数值编辑状态。
    g_mode = THRESHOLD_SETTING_WAIT_CONFIRM; // 进入待确认（浏览）模式
    g_current_index = 0;                     // 默认焦点放在第一个参数上
}

void ThresholdSetting_Exit(void)
{
    ThresholdSetting_SaveToFlash();    // 退出前自动触发掉电保存
    g_mode = THRESHOLD_SETTING_NORMAL; // 恢复为正常业务模式
}

uint8_t ThresholdSetting_GetCurrentIndex(void)
{
    return g_current_index;
}

const char *ThresholdSetting_GetItemName(uint8_t index)
{
    if (index >= g_item_count)
        return "Invalid";
    return g_items[index].name;
}

int ThresholdSetting_GetCurrentValue(uint8_t index)
{
    if (index >= g_item_count)
        return 0;
    return g_current_values[index];
}

void ThresholdSetting_SetCurrentValue(uint8_t index, int value)
{
    if (index >= g_item_count)
        return;

    g_current_values[index] = value;
    clamp_threshold_value(index); // 每次设置都必须过一遍安全网
    update_thresholds();
}

uint8_t ThresholdSetting_GetItemCount(void)
{
    return g_item_count;
}

ThresholdSettingMode ThresholdSetting_GetMode(void)
{
    return g_mode;
}

void ThresholdSetting_HandleKey(uint8_t key1, uint8_t key2, uint8_t key3, uint8_t key4)
{
    // 按键状态机说明：
    // 1. NORMAL：正常运行，不显示阈值设置界面
    // 2. WAIT_CONFIRM：浏览参数项，决定当前要改哪一项
    // 3. EDIT：修改当前参数值
    switch (g_mode)
    {
    case THRESHOLD_SETTING_NORMAL:
        // 在正常模式下，只有【长按按键1】才能唤醒并进入设置界面
        if (Key_Check(key1, KEY_LONG))
        {
            ThresholdSetting_Enter();
            // 清除按键状态缓冲，防止长按后误触发单次点击事件
            Key_Check(key1, KEY_SINGLE);
            Key_Check(key1, KEY_UP);
        }
        break;

    case THRESHOLD_SETTING_WAIT_CONFIRM:
        // 在选项浏览模式下：
        // KEY1 进入当前项编辑
        // KEY2/KEY3 切换参数项
        // KEY4 退出并保存
        if (Key_Check(key4, KEY_SINGLE))
        {
            // 单击按键4：退出并保存
            ThresholdSetting_Exit();
        }
        else if (Key_Check(key1, KEY_SINGLE))
        {
            // 单击按键1：选中当前参数，进入数值编辑状态
            g_mode = THRESHOLD_SETTING_EDIT;
        }
        else if (Key_Check(key2, KEY_SINGLE) || Key_Check(key2, KEY_REPEAT))
        {
            // 按键2：向上翻页 (使用取模运算实现循环滚动)
            g_current_index = (g_current_index + g_item_count - 1) % g_item_count;
        }
        else if (Key_Check(key3, KEY_SINGLE) || Key_Check(key3, KEY_REPEAT))
        {
            // 按键3：向下翻页
            g_current_index = (g_current_index + 1) % g_item_count;
        }
        break;

    case THRESHOLD_SETTING_EDIT:
        // 在数值编辑模式下：
        // KEY2 增加当前参数
        // KEY3 减小当前参数
        // KEY1 确认返回浏览层
        // KEY4 取消返回浏览层
        if (Key_Check(key1, KEY_SINGLE))
        {
            // 单击按键1：确认修改，退回到选项浏览状态
            g_mode = THRESHOLD_SETTING_WAIT_CONFIRM;
        }
        else if (Key_Check(key4, KEY_SINGLE))
        {
            // 单击按键4：取消/返回，同样退回到选项浏览状态
            g_mode = THRESHOLD_SETTING_WAIT_CONFIRM;
        }
        else if (Key_Check(key2, KEY_SINGLE) || Key_Check(key2, KEY_REPEAT))
        {
            // 按键2：意图增加数值 (+1)
            g_adjust_value = 1;
        }
        else if (Key_Check(key3, KEY_SINGLE) || Key_Check(key3, KEY_REPEAT))
        {
            // 按键3：意图减小数值 (-1)
            g_adjust_value = -1;
        }
        break;
    }
}

int ThresholdSetting_NeedAdjust(void)
{
    int ret = g_adjust_value;

    // 如果检测到了增减意图，将其乘以该阈值参数配置的【步进倍数】
    if (ret != 0 && g_current_index < g_item_count)
    {
        ret *= g_items[g_current_index].step;
    }

    g_adjust_value = 0; // 处理完毕后清空标志位
    return ret;
}

void ThresholdSetting_Display(void)
{
    OLED_Clear();

    // 顶部标题栏，显示当前焦点的参数名
    OLED_Printf(0, 0, OLED_8X16, "SET:%s", ThresholdSetting_GetItemName(g_current_index));

    if (g_mode == THRESHOLD_SETTING_WAIT_CONFIRM)
    {
        // 浏览模式下的 UI 提示符为 "->"，
        // 表示当前只是选中这一项，还没有真正开始改值。
        OLED_Printf(0, 16, OLED_8X16, "->%d",
                    ThresholdSetting_GetCurrentValue(g_current_index));
        OLED_Printf(0, 32, OLED_8X16, "K1:Edit K2/3:Sel");
        OLED_Printf(0, 48, OLED_8X16, "K4:Exit");
    }
    else if (g_mode == THRESHOLD_SETTING_EDIT)
    {
        // 编辑模式下的 UI 提示符为 "<-"，
        // 表示此时按键动作会直接影响当前参数数值。
        OLED_Printf(0, 16, OLED_8X16, "%d<-",
                    ThresholdSetting_GetCurrentValue(g_current_index));
        OLED_Printf(0, 32, OLED_8X16, "K2:+ K3:-");
        OLED_Printf(0, 48, OLED_8X16, "K1:OK K4:Cancel");
    }

    OLED_Update();
}
