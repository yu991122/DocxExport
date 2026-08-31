#ifndef DOCXHELPER_H
#define DOCXHELPER_H

#include <QObject>
#include <QVariantMap>
#include <QVariantList>

#include <functional>
#include <QDomDocument>
#include <QDomElement>

#include <QtGui/5.12.8/QtGui/private/qzipreader_p.h>
#include <QtGui/5.12.8/QtGui/private/qzipwriter_p.h>

#include <QTemporaryDir>
#include <QFile>
#include <QDir>
#include <QRegularExpression>
#include <QDateTime>
#include <QDebug>

QT_BEGIN_NAMESPACE
class QZipWriter;
QT_END_NAMESPACE

class DocxHelper : public QObject
{
    Q_OBJECT

public:
    explicit DocxHelper(QObject *parent = nullptr);

    Q_INVOKABLE bool exportDocx();

private:
    bool replaceAllPlaceholder(QDomNode node, const QVariantMap &data);

    void addDirToZip(QZipWriter &zip, const QString &srcDir, const QString &zipInnerPath);
    // 处理图片占位 {{pic}}
    bool processImagePlaceholder(const QString &tempDirPath, const QString &imgLocalPath);
};

#endif // DOCXHELPER_H
