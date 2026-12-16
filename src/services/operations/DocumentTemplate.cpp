#include "services/operations/DocumentTemplate.h"

#include <QList>
#include <QPair>

#include <archive.h>
#include <archive_entry.h>

namespace miaolan {
namespace services {
namespace {

using Part = QPair<QString, QByteArray>;

// 把若干公共部件写成内存 ZIP（docx/xlsx/pptx 的容器格式）。
bool writeZipParts(const QList<Part> &parts, QByteArray *output)
{
    if (!output) {
        return false;
    }
    QByteArray buffer(1 << 20, '\0');
    size_t used = 0;
    struct archive *handle = archive_write_new();
    if (!handle) {
        return false;
    }
    archive_write_set_format_zip(handle);
    if (archive_write_open_memory(handle, buffer.data(),
                                  static_cast<size_t>(buffer.size()), &used)
        != ARCHIVE_OK) {
        archive_write_free(handle);
        return false;
    }
    bool ok = true;
    for (const Part &part : parts) {
        struct archive_entry *entry = archive_entry_new();
        if (!entry) {
            ok = false;
            break;
        }
        const QByteArray name = part.first.toUtf8();
        archive_entry_set_pathname(entry, name.constData());
        archive_entry_set_filetype(entry, AE_IFREG);
        archive_entry_set_perm(entry, 0644);
        archive_entry_set_size(entry, static_cast<la_int64_t>(part.second.size()));
        if (archive_write_header(handle, entry) != ARCHIVE_OK) {
            archive_entry_free(entry);
            ok = false;
            break;
        }
        if (!part.second.isEmpty()
            && archive_write_data(handle, part.second.constData(),
                                  static_cast<size_t>(part.second.size()))
                   != static_cast<la_ssize_t>(part.second.size())) {
            archive_entry_free(entry);
            ok = false;
            break;
        }
        archive_entry_free(entry);
    }
    if (archive_write_close(handle) != ARCHIVE_OK) {
        ok = false;
    }
    archive_write_free(handle);
    if (!ok) {
        return false;
    }
    output->resize(static_cast<int>(used));
    // archive_write_open_memory 直接写入 buffer 数据区，复制到输出。
    output->replace(0, static_cast<int>(used), buffer.constData(), static_cast<int>(used));
    return true;
}

const char *const kXmlDecl = R"(<?xml version="1.0" encoding="UTF-8" standalone="yes"?>)";

QByteArray xml(const QString &body)
{
    return QByteArray(kXmlDecl) + QByteArray("\n") + body.toUtf8();
}

QByteArray buildDocx()
{
    QList<Part> parts;
    parts.append({"word/document.xml", xml(QStringLiteral(
        R"(<w:document xmlns:w="http://schemas.openxmlformats.org/wordprocessingml/2006/main"><w:body><w:p><w:r><w:t xml:space="preserve"></w:t></w:r></w:p><w:sectPr><w:pgSz w:w="11906" w:h="16838"/><w:pgMar w:top="1440" w:right="1800" w:bottom="1440" w:left="1800" w:header="851" w:footer="992" w:gutter="0"/></w:sectPr></w:body></w:document>)"))});
    parts.append({"[Content_Types].xml", xml(QStringLiteral(
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/word/document.xml" ContentType="application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"/></Types>)"))});
    parts.append({"_rels/.rels", xml(QStringLiteral(
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="word/document.xml"/></Relationships>)"))});
    QByteArray result;
    if (!writeZipParts(parts, &result)) {
        return QByteArray();
    }
    return result;
}

QByteArray buildXlsx()
{
    QList<Part> parts;
    parts.append({"xl/workbook.xml", xml(QStringLiteral(
        R"(<workbook xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships"><sheets><sheet name="Sheet1" sheetId="1" r:id="rId1"/></sheets></workbook>)"))});
    parts.append({"xl/_rels/workbook.xml.rels", xml(QStringLiteral(
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet" Target="worksheets/sheet1.xml"/><Relationship Id="rId2" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles" Target="styles.xml"/></Relationships>)"))});
    parts.append({"xl/worksheets/sheet1.xml", xml(QStringLiteral(
        R"(<worksheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><sheetData/></worksheet>)"))});
    parts.append({"xl/styles.xml", xml(QStringLiteral(
        R"(<styleSheet xmlns="http://schemas.openxmlformats.org/spreadsheetml/2006/main"><fonts count="1"><font><sz val="11"/><name val="Calibri"/></font></fonts><fills count="2"><fill><patternFill patternType="none"/></fill><fill><patternFill patternType="gray125"/></fill></fills><borders count="1"><border><left/><right/><top/><bottom/><diagonal/></border></borders><cellStyleXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0"/></cellStyleXfs><cellXfs count="1"><xf numFmtId="0" fontId="0" fillId="0" borderId="0" xfId="0"/></cellXfs></styleSheet>)"))});
    parts.append({"[Content_Types].xml", xml(QStringLiteral(
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/xl/workbook.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.sheet.main+xml"/><Override PartName="/xl/worksheets/sheet1.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml"/><Override PartName="/xl/styles.xml" ContentType="application/vnd.openxmlformats-officedocument.spreadsheetml.styles+xml"/></Types>)"))});
    parts.append({"_rels/.rels", xml(QStringLiteral(
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="xl/workbook.xml"/></Relationships>)"))});
    QByteArray result;
    if (!writeZipParts(parts, &result)) {
        return QByteArray();
    }
    return result;
}

const char *const kPptNs =
    R"(xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:r="http://schemas.openxmlformats.org/officeDocument/2006/relationships" xmlns:p="http://schemas.openxmlformats.org/presentationml/2006/main")";

QString emptySpTree()
{
    return QStringLiteral(
        R"(<p:spTree><p:nvGrpSpPr><p:cNvPr id="1" name=""/><p:cNvGrpSpPr/><p:nvPr/></p:nvGrpSpPr><p:grpSpPr><a:xfrm><a:off x="0" y="0"/><a:ext cx="0" cy="0"/><a:chOff x="0" y="0"/><a:chExt cx="0" cy="0"/></a:xfrm></p:grpSpPr></p:spTree>)");
}

QByteArray buildPptx()
{
    const QString ns = QString::fromLatin1(kPptNs);
    const QString relBase = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    QList<Part> parts;
    parts.append({"ppt/presentation.xml", xml(QStringLiteral(
        R"(<p:presentation %1><p:sldMasterIdLst><p:sldMasterId id="2147483648" r:id="rId1"/></p:sldMasterIdLst><p:sldIdLst><p:sldId id="256" r:id="rId2"/></p:sldIdLst><p:sldSz cx="9144000" cy="6858000"/><p:notesSz cx="6858000" cy="9144000"/></p:presentation>)")
        .arg(ns))});
    parts.append({"ppt/_rels/presentation.xml.rels", xml(QStringLiteral(
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="%1slideMaster" Target="slideMasters/slideMaster1.xml"/><Relationship Id="rId2" Type="%1slide" Target="slides/slide1.xml"/><Relationship Id="rId3" Type="%1theme" Target="theme/theme1.xml"/></Relationships>)")
        .arg(relBase))});
    parts.append({"ppt/slideMasters/slideMaster1.xml", xml(QStringLiteral(
        R"(<p:sldMaster %1><p:cSld>%2</p:cSld><p:clrMap bg1="lt1" tx1="dk1" bg2="lt2" tx2="dk2" accent1="accent1" accent2="accent2" accent3="accent3" accent4="accent4" accent5="accent5" accent6="accent6" hlink="hlink" folHlink="folHlink"/><p:sldLayoutIdLst><p:sldLayoutId id="2147483649" r:id="rId1"/></p:sldLayoutIdLst><p:txStyles><p:titleStyle><a:lvl1pPr algn="l"><a:defRPr sz="4400" kern="1200"><a:solidFill><a:schemeClr val="tx1"/></a:solidFill><a:latin typeface="+mj-lt"/><a:ea typeface="+mj-ea"/><a:cs typeface="+mj-cs"/></a:defRPr></a:lvl1pPr></p:titleStyle><p:bodyStyle><a:lvl1pPr marL="342900" indent="-342900" algn="l" defTabSz="914400" rtl="0" eaLnBrk="1" latinLnBrk="0" hangingPunct="1"><a:defRPr sz="3200" kern="1200"><a:solidFill><a:schemeClr val="tx1"/></a:solidFill><a:latin typeface="+mn-lt"/><a:ea typeface="+mn-ea"/><a:cs typeface="+mn-cs"/></a:defRPr></a:lvl1pPr></p:bodyStyle><p:otherStyle><a:defPPr><a:defRPr lang="zh-CN"/></a:defPPr></p:otherStyle></p:txStyles></p:sldMaster>)")
        .arg(ns, emptySpTree()))});
    parts.append({"ppt/slideMasters/_rels/slideMaster1.xml.rels", xml(QStringLiteral(
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="%1slideLayout" Target="../slideLayouts/slideLayout1.xml"/><Relationship Id="rId2" Type="%1theme" Target="../theme/theme1.xml"/></Relationships>)")
        .arg(relBase))});
    parts.append({"ppt/slideLayouts/slideLayout1.xml", xml(QStringLiteral(
        R"(<p:sldLayout %1 type="blank"><p:cSld>%2</p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:sldLayout>)")
        .arg(ns, emptySpTree()))});
    parts.append({"ppt/slideLayouts/_rels/slideLayout1.xml.rels", xml(QStringLiteral(
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="%1slideMaster" Target="../slideMasters/slideMaster1.xml"/></Relationships>)")
        .arg(relBase))});
    parts.append({"ppt/slides/slide1.xml", xml(QStringLiteral(
        R"(<p:sld %1><p:cSld>%2</p:cSld><p:clrMapOvr><a:masterClrMapping/></p:clrMapOvr></p:sld>)")
        .arg(ns, emptySpTree()))});
    parts.append({"ppt/slides/_rels/slide1.xml.rels", xml(QStringLiteral(
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="%1slideLayout" Target="../slideLayouts/slideLayout1.xml"/></Relationships>)")
        .arg(relBase))});
    parts.append({"ppt/theme/theme1.xml", xml(QStringLiteral(
        R"(<a:theme xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" name="Office Theme"><a:themeElements><a:clrScheme name="Office"><a:dk1><a:sysClr val="windowText" lastClr="000000"/></a:dk1><a:lt1><a:sysClr val="window" lastClr="FFFFFF"/></a:lt1><a:dk2><a:srgbClr val="1F497D"/></a:dk2><a:lt2><a:srgbClr val="EEECE1"/></a:lt2><a:accent1><a:srgbClr val="4F81BD"/></a:accent1><a:accent2><a:srgbClr val="C0504D"/></a:accent2><a:accent3><a:srgbClr val="9BBB59"/></a:accent3><a:accent4><a:srgbClr val="8064A2"/></a:accent4><a:accent5><a:srgbClr val="4BACC6"/></a:accent5><a:accent6><a:srgbClr val="F79646"/></a:accent6><a:hlink><a:srgbClr val="0000FF"/></a:hlink><a:folHlink><a:srgbClr val="800080"/></a:folHlink></a:clrScheme><a:fontScheme name="Office"><a:majorFont><a:latin typeface="Calibri"/><a:ea typeface=""/><a:cs typeface=""/></a:majorFont><a:minorFont><a:latin typeface="Calibri"/><a:ea typeface=""/><a:cs typeface=""/></a:minorFont></a:fontScheme><a:fmtScheme name="Office"><a:fillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:fillStyleLst><a:lnStyleLst><a:ln w="9525"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln><a:ln w="25400"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln><a:ln w="38100"><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:ln></a:lnStyleLst><a:effectStyleLst><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle><a:effectStyle><a:effectLst/></a:effectStyle></a:effectStyleLst><a:bgFillStyleLst><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill><a:solidFill><a:schemeClr val="phClr"/></a:solidFill></a:bgFillStyleLst></a:fmtScheme></a:themeElements></a:theme>)"))});
    parts.append({"[Content_Types].xml", xml(QStringLiteral(
        R"(<Types xmlns="http://schemas.openxmlformats.org/package/2006/content-types"><Default Extension="rels" ContentType="application/vnd.openxmlformats-package.relationships+xml"/><Default Extension="xml" ContentType="application/xml"/><Override PartName="/ppt/presentation.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.presentation.main+xml"/><Override PartName="/ppt/slideMasters/slideMaster1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideMaster+xml"/><Override PartName="/ppt/slideLayouts/slideLayout1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slideLayout+xml"/><Override PartName="/ppt/slides/slide1.xml" ContentType="application/vnd.openxmlformats-officedocument.presentationml.slide+xml"/><Override PartName="/ppt/theme/theme1.xml" ContentType="application/vnd.openxmlformats-officedocument.theme+xml"/></Types>)"))});
    parts.append({"_rels/.rels", xml(QStringLiteral(
        R"(<Relationships xmlns="http://schemas.openxmlformats.org/package/2006/relationships"><Relationship Id="rId1" Type="http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument" Target="ppt/presentation.xml"/></Relationships>)"))});
    QByteArray result;
    if (!writeZipParts(parts, &result)) {
        return QByteArray();
    }
    return result;
}

} // namespace

QString DocumentTemplate::extension(DocumentKind kind)
{
    switch (kind) {
    case DocumentKind::Text:
        return QStringLiteral(".txt");
    case DocumentKind::Markdown:
        return QStringLiteral(".md");
    case DocumentKind::Word:
        return QStringLiteral(".docx");
    case DocumentKind::Excel:
        return QStringLiteral(".xlsx");
    case DocumentKind::PowerPoint:
        return QStringLiteral(".pptx");
    }
    return QStringLiteral(".txt");
}

QString DocumentTemplate::defaultBaseName(DocumentKind kind)
{
    switch (kind) {
    case DocumentKind::Text:
        return QStringLiteral("新建文本文档");
    case DocumentKind::Markdown:
        return QStringLiteral("新建 Markdown 文档");
    case DocumentKind::Word:
        return QStringLiteral("新建 Word 文档");
    case DocumentKind::Excel:
        return QStringLiteral("新建 Excel 表格");
    case DocumentKind::PowerPoint:
        return QStringLiteral("新建 PowerPoint 演示文稿");
    }
    return QStringLiteral("新建文档");
}

QByteArray DocumentTemplate::content(DocumentKind kind)
{
    switch (kind) {
    case DocumentKind::Text:
        return QByteArray();
    case DocumentKind::Markdown:
        return QByteArray("# 标题\n\n");
    case DocumentKind::Word:
        return buildDocx();
    case DocumentKind::Excel:
        return buildXlsx();
    case DocumentKind::PowerPoint:
        return buildPptx();
    }
    return QByteArray();
}

} // namespace services
} // namespace miaolan
