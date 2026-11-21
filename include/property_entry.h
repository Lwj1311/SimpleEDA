#ifndef PROPERTY_ENTRY_H
#define PROPERTY_ENTRY_H

#include <QString>
#include <QVariant>
#include <functional>
// PropertyEntry.h
enum class PROP_TYPE : int
{
    TEXT,
    NUMBER,
    COLOR,
    BOOLEAN,
    READ_ONLY,
    LIST
};

struct PROPERTY_ENTRY {
    QString group;          // 分组名，如 "基础属性"
    QString name;           // 属性名，如 "线宽"
    QVariant value;         // 当前值
    PROP_TYPE type;          // UI 渲染类型
    
    // 关键：当用户在 UI 修改值时调用的回调函数
    std::function<void(QVariant)> setter; 
    // 用于存储 QStringList 选项
    std::optional<QVariant> extraData;
};






#endif