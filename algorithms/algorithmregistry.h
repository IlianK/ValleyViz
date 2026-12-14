#pragma once
#include "optimizer.h"

#include <QString>
#include <QStringList>
#include <memory>

// Every method by key, in the order in which the app shows them
namespace AlgorithmRegistry {
QStringList keys();
std::unique_ptr<Optimizer> create(const QString &key);
QString displayName(const QString &key);
}
