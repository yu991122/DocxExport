#include "docxhelper.h"
#include <QtGui/private/qzipreader_p.h>
#include <QtGui/private/qzipwriter_p.h>
//#include <QZipReader>
//#include <QZipWriter>


DocxHelper ::DocxHelper (QObject *parent) : QObject(parent)
{

}

// QML按钮点击直接调用这个函数，全部参数写死在C++内部
bool DocxHelper::exportDocx()
{
    //1、demo_template是模板，需要将填写的内容部分用占位符替代 格式{{...}}
    QString templatePath = "D:/demo_template.docx";
    QString outputPath = "D:/export_result.docx";

    //2、用simpleData存储要填写的内容
    QVariantMap simpleData;
    simpleData["fill_time"] = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    simpleData["name"] = QString::fromLocal8Bit("张三");
    simpleData["phone"] = "13800001111";
    simpleData["age"] = "25";

    //3、生成临时文件夹--用于暂存解压docx模板的文件
    QTemporaryDir tempDir;
    if (!tempDir.isValid())
        return false;

    //4、解压docx
    QZipReader reader(templatePath);
    bool ok = reader.extractAll(tempDir.path());
    reader.close();
    if (!ok)
        return false;

    //4、找到xml文件，读取内容到QString
    QFile xmlFile(tempDir.filePath("word/document.xml"));
    if (!xmlFile.open(QIODevice::ReadOnly))
        return false;
    QString xmlContent = xmlFile.readAll();
    xmlFile.close();

    //5、QString解析成内存DOM树
    QDomDocument domDoc;
    QString errMsg;
    if (!domDoc.setContent(xmlContent, true, &errMsg))
    {
        qWarning() << errMsg;
        return false;
    }

    //6、替换全局占位符 fill_time
    replaceAllPlaceholder(domDoc.documentElement(), simpleData);

    //7、domDoc写回xml文件中
    if (!xmlFile.open(QIODevice::WriteOnly))
        return false;
    QTextStream stream(&xmlFile);
    domDoc.save(stream,4);
    xmlFile.close();

    //====新增：处理图片占位 {{pic}} 【必须放在domDoc.save之后，避免QDom序列化破坏r:embed属性】 ==================
    bool picOk = processImagePlaceholder(tempDir.path(), "D:/img_pic.jpg");
    if(!picOk)
    {
        qWarning()<<"Image placeholder processing failed";
    }
    //================================================

    //8、打包压缩输出docx
    QZipWriter zipWriter(outputPath);
    addDirToZip(zipWriter, tempDir.path(), "");
    zipWriter.close();

    qDebug() << "Export completed:" << outputPath;
    return true;
}

bool DocxHelper::replaceAllPlaceholder(QDomNode node, const QVariantMap &data)
{
    QDomNode nextNode = node.nextSibling();
    if(node.isText())
    {
        QDomText textNode = node.toText();
        QString text = textNode.data();
        QRegularExpression reg(R"(\{\{(\w+)\}\})");
        QRegularExpressionMatchIterator iter = reg.globalMatch(text);
        while(iter.hasNext())
        {
            auto match = iter.next();
            QString key = match.captured(1);
            if(data.contains(key))
            {
                QString val = data[key].toString();
                text.replace(match.capturedStart(), match.capturedLength(), val);
            }
        }
        textNode.setData(text);
    }

    if(!node.firstChild().isNull())
    {
        replaceAllPlaceholder(node.firstChild(), data);
    }
    if(!nextNode.isNull())
    {
        replaceAllPlaceholder(nextNode, data);
    }
    return true;
}

void DocxHelper::addDirToZip(QZipWriter &zip, const QString &srcDir, const QString &zipInnerPath)
{
    QDir dir(srcDir);
    auto entryList = dir.entryList(QDir::NoDotAndDotDot | QDir::Files | QDir::Dirs);
    for(const auto &entry : entryList)
    {
        QString fullSrcPath = dir.filePath(entry);
        QString innerPath = zipInnerPath + entry;
        QFileInfo info(fullSrcPath);
        if(info.isDir())
        {
            addDirToZip(zip, fullSrcPath, innerPath + "/");
        }
        else if(info.isFile())
        {
            QFile file(fullSrcPath);
            if(file.open(QIODevice::ReadOnly))
            {
                zip.addFile(innerPath, file.readAll());
                file.close();
            }
        }
    }
}

bool DocxHelper::processImagePlaceholder(const QString &tempDirPath,  const QString &imgLocalPath)
{
    // DOCX 本质上是一个 ZIP 压缩包。
    // 解压后，图片通常位于：
    // word/media/
    QString mediaDir = tempDirPath + "/word/media";

    QDir dir;
    if (!dir.exists(mediaDir)) {
        if (!dir.mkpath(mediaDir)) {
            qWarning() << "Failed to create image directory:" << mediaDir;
            return false;
        }
    }

    // 复制用户实际要插入的图片到 DOCX 的 media 目录。
    // 后面的 document.xml 会通过 Relationship 找到这张图片。
    QString destImgPath = mediaDir + "/image1.jpeg";

    QFile::remove(destImgPath);

    QFile srcImg(imgLocalPath);

    if (!srcImg.open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to open the image:"
                   << imgLocalPath
                   << srcImg.errorString();
        return false;
    }

    QByteArray imageData = srcImg.readAll();
    srcImg.close();

    QFile destImg(destImgPath);

    if (!destImg.open(QIODevice::WriteOnly)) {
        qWarning() << "Failed to create image:"
                   << destImgPath
                   << destImg.errorString();
        return false;
    }

    destImg.write(imageData);
    destImg.close();

    // 1. 修改 document.xml.rels
    QString relsPath = tempDirPath + "/word/_rels/document.xml.rels";

    QFile relFile(relsPath);

    if (!relFile.open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to open document.xml.rels";
        return false;
    }

    QByteArray relBytes = relFile.readAll();
    relFile.close();

    QDomDocument relDom;
    QString err;

    if (!relDom.setContent(relBytes, true, &err)) {
        qWarning() << "rels parsing failed:" << err;
        return false;
    }

    QDomElement root = relDom.documentElement();

    // 2. 找到当前最大的 rId，然后生成新的 rId
    int maxRid = 0;

    QDomNodeList relList = root.elementsByTagName("Relationship");

    for (int i = 0; i < relList.size(); ++i) {
        QDomElement e = relList.at(i).toElement();
        QString ridStr = e.attribute("Id");

        if (ridStr.startsWith("rId")) {
            bool ok = false;
            int num = ridStr.mid(3).toInt(&ok);

            if (ok && num > maxRid) {
                maxRid = num;
            }
        }
    }

    QString newRId = QString("rId%1").arg(maxRid + 1);

    // 3. 添加图片 Relationship
    QDomElement newRel = relDom.createElement("Relationship");

    newRel.setAttribute("Id", newRId);

    newRel.setAttribute(
        "Type",
        "http://schemas.openxmlformats.org/officeDocument/2006/relationships/image");

    newRel.setAttribute(
        "Target",
        "media/image1.jpeg");

    root.appendChild(newRel);

    // 写回 document.xml.rels
    if (!relFile.open(QIODevice::WriteOnly)) {
        qWarning() << "Failed to write to document.xml.rels";
        return false;
    }

    relFile.write(relDom.toByteArray(4));
    relFile.close();

    // 4. 打开 document.xml，需要在这里找到模板中的，然后把它替换成真正的 Word 图片 XML
    QString docXmlPath = tempDirPath + "/word/document.xml";

    QFile docFile(docXmlPath);

    if (!docFile.open(QIODevice::ReadOnly)) {
        qWarning() << "Failed to open document.xml";
        return false;
    }

    QByteArray docBytes = docFile.readAll();
    docFile.close();

    QDomDocument docDom;

    if (!docDom.setContent(docBytes, true, &err)) {
        qWarning() << "document.xml 解析失败:" << err;
        return false;
    }

    // 5. 遍历 document.xml，寻找 {{pic}}
    bool found = false;
    std::function<void(QDomNode)> traverse =
            [&](QDomNode node)
    {
        if (found) {
            return;
        }
        if (node.isText()) {
            QDomText textNode = node.toText();
            QString text = textNode.data().trimmed();

            if (text == "{{pic}}") {
                found = true;
                QDomNode parentRun = node.parentNode();
                QDomElement wR = parentRun.toElement();
                QDomElement wP = wR.parentNode().toElement();

                // 6. 构造 Word 图片 XML
                QString picXml =
                        QString(R"(
                <w:r xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"
                      xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing"
                      xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main"
                      xmlns:pic="http://schemas.openxmlformats.org/drawingml/2006/picture"
                      xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships">
                <w:drawing>
                <wp:inline distT="0" distB="0" distL="114300" distR="114300">
                <wp:extent cx="4600575" cy="2588260"/>
                <wp:effectExtent l="0" t="0" r="9525" b="2540"/>
                <wp:docPr id="1" name="图片 1" descr="img_pic"/>
                <wp:cNvGraphicFramePr>
                <a:graphicFrameLocks noChangeAspect="1"/>
                </wp:cNvGraphicFramePr>
                <a:graphic>
                <a:graphicData uri="http://schemas.openxmlformats.org/drawingml/2006/picture">
                <pic:pic>
                <pic:nvPicPr>
                <pic:cNvPr id="1" name="图片 1" descr="img_pic"/>
                <pic:cNvPicPr>
                <a:picLocks noChangeAspect="1"/>
                </pic:cNvPicPr>
                </pic:nvPicPr>
                <pic:blipFill>
                <a:blip r:embed="%1"/>
                <a:stretch>
                <a:fillRect/>
                </a:stretch>
                </pic:blipFill>
                <pic:spPr>
                <a:xfrm>
                <a:off x="0" y="0"/>
                <a:ext cx="4600575" cy="2588260"/>
                </a:xfrm>
                <a:prstGeom prst="rect">
                <a:avLst/>
                </a:prstGeom>
                </pic:spPr>
                </pic:pic>
                </a:graphicData>
                </a:graphic>
                </wp:inline>
                </w:drawing>
                </w:r>
                )").arg(newRId);

                // 7. 把字符串形式的图片 XML 转成 QDomDocument
                QDomDocument picDom;
                QString picErr;

                if (!picDom.setContent(picXml, true, &picErr)) {
                    qWarning() << "Image XML parsing failed:"
                               << picErr;
                    return;
                }

                QDomElement newRun = picDom.documentElement();

                // 8. 把图片 XML 导入原来的 document.xml
                QDomNode importedNode =
                        docDom.importNode(newRun, true);

                // 9. 用图片 <w:r> 替换原来的 {{pic}} <w:r>
                wP.replaceChild(importedNode, wR);

                qDebug() << "Successfully hit {{pic}} and replaced the image";
            }
        }

        // 10. 继续遍历 XML 子节点
        QDomNode child = node.firstChild();

        while (!child.isNull() && !found) {
            traverse(child);
            child = child.nextSibling();
        }
    };

    traverse(docDom.documentElement());

    if (!found) {
        qWarning() << "{{pic}} placeholder not found";
        return false;
    }

    // 11. 把修改后的 document.xml 写回磁盘
    if (!docFile.open(QIODevice::WriteOnly)) {
        qWarning() << "Failed to write to document.xml";
        return false;
    }

    docFile.write(docDom.toByteArray(4));
    docFile.close();

    qDebug() << "Image inserted successfully:" << imgLocalPath;

    return true;
}
