#pragma once

#include <QColor>
#include <QString>
#include <QStringList>
#include <QImage>
#include <QRectF>
#include <QMutex>
#include <QHash>
#include <QVariantMap>
#include <vector>

#include <mupdf/fitz.h>
#include <mupdf/pdf.h>

namespace pdf {

struct OutlineItem
{
    QString title;
    int page = -1;
    bool open = false;
    std::vector<OutlineItem> children;
};

struct TextChar
{
    int code = 0;
    QRectF quad;
};

struct TextLine
{
    std::vector<TextChar> chars;
    QRectF boundingBox() const;
    QString text() const;
};

struct TextBlock
{
    std::vector<TextLine> lines;
};

struct PageText
{
    std::vector<TextBlock> blocks;
    QString plainText() const;
};

struct Link
{
    QRectF rect;
    int targetPage = -1;
    float targetX = 0.0f;
    float targetY = 0.0f;
    QString uri;
};

struct PageHit
{
    int page = -1;
    std::vector<QRectF> quads;
    QString snippet;
};

enum class AnnotationKind
{
    Highlight,
    Underline,
    StrikeOut,
    Squiggly,
    StickyNote
};

class Document
{
public:
    static Document *open(const QString &path, QString *errorOut);
    ~Document();

    Document(const Document &) = delete;
    Document &operator=(const Document &) = delete;

    QString path() const { return m_path; }
    QString fileName() const;
    bool isPdf() const { return m_pdf != nullptr; }
    bool isModified() const { return m_modified; }

    bool needsPassword() const;
    bool authenticate(const QString &password);

    int pageCount() const;

    fz_rect pageBounds(int page) const;

    QImage renderPage(int page, qreal zoom, int rotation) const;
    QImage renderThumbnail(int page, int targetWidth) const;

    PageText extractText(int page) const;
    PageHit searchPage(int page, const QString &needle, int maxHits = 512) const;

    OutlineItem loadOutline() const;
    std::vector<Link> loadLinks(int page) const;

    QVariantMap metadata() const;

    bool savePagesTo(const std::vector<int> &pages, const QString &outPath, QString *errorOut) const;

    bool saveIncremental(QString *errorOut);
    bool saveAs(const QString &path, QString *errorOut);

    Document *mergedWith(const QStringList &paths, QString *errorOut) const;
    Document *withPageList(const std::vector<int> &pages, QString *errorOut) const;
    bool rotatePagesSaved(const std::vector<int> &pages, int deltaDegrees, QString *errorOut);
    static Document *fromImages(const QStringList &imagePaths, QString *errorOut);

    bool addAnnotation(AnnotationKind kind, int page,
                       const std::vector<QRectF> &quads,
                       const QString &text, const QColor &color,
                       QString *errorOut);

public:
    struct FzLockState
    {
        QMutex mutex[FZ_LOCK_MAX];
    };

private:
    explicit Document(fz_context *baseCtx);
    fz_context *ctx() const;
    void convertOutline(const fz_outline *node, OutlineItem &parent) const;
    static QRectF qRect(const fz_quad &q);
    static fz_quad fzQuad(const QRectF &r);
    static fz_matrix makeMatrix(qreal zoom, int rotation);


    QString m_path;
    fz_context *m_baseCtx = nullptr;
    fz_document *m_doc = nullptr;
    pdf_document *m_pdf = nullptr;
    mutable QMutex m_ctxMutex;
    mutable QHash<Qt::HANDLE, fz_context *> m_threadCtxs;
    bool m_modified = false;
    FzLockState *m_locks = nullptr;
};

} // namespace pdf
