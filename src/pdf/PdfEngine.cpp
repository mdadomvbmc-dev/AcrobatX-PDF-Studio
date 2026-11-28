#include "pdf/PdfEngine.h"

#include <QColor>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QThread>
#include <algorithm>
#include <cstring>

namespace pdf {

namespace {

QRectF toQRect(const fz_rect &r)
{
    return QRectF(r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0);
}

fz_rect toFzRect(const QRectF &r)
{
    fz_rect out;
    out.x0 = float(r.left());
    out.y0 = float(r.top());
    out.x1 = float(r.right());
    out.y1 = float(r.bottom());
    return out;
}

} // namespace

static void fzLock(void *user, int lock)
{
    static_cast<Document::FzLockState *>(user)->mutex[lock].lock();
}

static void fzUnlock(void *user, int lock)
{
    static_cast<Document::FzLockState *>(user)->mutex[lock].unlock();
}

Document::Document(fz_context *baseCtx)
    : m_baseCtx(baseCtx)
{
    m_locks = new FzLockState;
}

Document::~Document()
{
    if (m_baseCtx) {
        {
            QMutexLocker lock(&m_ctxMutex);
            for (fz_context *clone : m_threadCtxs)
                fz_drop_context(clone);
            m_threadCtxs.clear();
        }
        if (m_doc)
            fz_drop_document(m_baseCtx, m_doc);
        fz_drop_context(m_baseCtx);
    }
    delete m_locks;
}

Document *Document::open(const QString &path, QString *errorOut)
{
    Document *holder = new Document(nullptr);

    fz_locks_context locks;
    locks.user = holder->m_locks;
    locks.lock = &fzLock;
    locks.unlock = &fzUnlock;

    fz_context *base = fz_new_context(nullptr, &locks, 256 << 20);
    if (!base) {
        delete holder;
        if (errorOut)
            *errorOut = QStringLiteral("Failed to initialize the PDF engine.");
        return nullptr;
    }
    holder->m_baseCtx = base;

    int failed = 0;
    fz_try(base) {
        fz_register_document_handlers(base);
        const QByteArray encoded = QDir::toNativeSeparators(path).toLocal8Bit();
        holder->m_doc = fz_open_document(base, encoded.constData());
    }
    fz_catch(base) {
        failed = 1;
        if (errorOut) {
            const char *msg = fz_caught_message(base);
            *errorOut = msg ? QString::fromUtf8(msg)
                            : QStringLiteral("Could not open %1.").arg(path);
        }
    }

    if (failed) {
        delete holder;
        return nullptr;
    }

    holder->m_path = path;
    holder->m_pdf = pdf_document_from_fz_document(base, holder->m_doc);
    return holder;
}

fz_context *Document::ctx() const
{
    QMutexLocker lock(&m_ctxMutex);
    const Qt::HANDLE tid = QThread::currentThreadId();
    auto it = m_threadCtxs.constFind(tid);
    if (it != m_threadCtxs.constEnd())
        return it.value();
    fz_context *clone = fz_clone_context(m_baseCtx);
    m_threadCtxs.insert(tid, clone);
    return clone;
}

bool Document::needsPassword() const
{
    fz_context *c = ctx();
    int needed = 0;
    fz_try(c)
        needed = fz_needs_password(c, m_doc);
    fz_catch(c)
        needed = 0;
    return needed != 0;
}

bool Document::authenticate(const QString &password)
{
    fz_context *c = ctx();
    int ok = 0;
    fz_try(c)
        ok = fz_authenticate_password(c, m_doc, password.toUtf8().constData());
    fz_catch(c)
        ok = 0;
    return ok != 0;
}

int Document::pageCount() const
{
    fz_context *c = ctx();
    int count = 0;
    fz_try(c)
        count = fz_count_pages(c, m_doc);
    fz_catch(c)
        count = 0;
    return count;
}

fz_rect Document::pageBounds(int page) const
{
    fz_context *c = ctx();
    fz_rect bounds = { 0, 0, 612, 792 };
    fz_page *pagePtr = nullptr;
    fz_try(c) {
        pagePtr = fz_load_page(c, m_doc, page);
        if (pagePtr)
            bounds = fz_bound_page(c, pagePtr);
    }
    fz_always(c) {
        if (pagePtr)
            fz_drop_page(c, pagePtr);
    }
    fz_catch(c) {
        bounds = { 0, 0, 612, 792 };
    }
    return bounds;
}

fz_matrix Document::makeMatrix(qreal zoom, int rotation)
{
    fz_matrix ctm = fz_scale(float(zoom), float(zoom));
    if (rotation)
        ctm = fz_pre_rotate(ctm, float(rotation));
    return ctm;
}

QImage Document::renderPage(int page, qreal zoom, int rotation) const
{
    fz_context *c = ctx();
    QImage result;
    std::vector<unsigned char> buffer;
    int width = 0, height = 0, stride = 0;

    fz_page *pagePtr = nullptr;
    fz_pixmap *pix = nullptr;
    fz_device *dev = nullptr;

    fz_try(c) {
        pagePtr = fz_load_page(c, m_doc, page);

        fz_rect bounds = fz_bound_page(c, pagePtr);
        fz_matrix ctm = makeMatrix(zoom, rotation);
        fz_rect transformed = fz_transform_rect(bounds, ctm);
        ctm = fz_concat(ctm, fz_translate(-transformed.x0, -transformed.y0));

        fz_irect bbox = fz_round_rect(transformed);
        pix = fz_new_pixmap_with_bbox(c, fz_device_rgb(c), bbox, nullptr, 0);
        fz_clear_pixmap_with_value(c, pix, 0xff);

        dev = fz_new_draw_device(c, ctm, pix);
        fz_run_page(c, pagePtr, dev, fz_identity, nullptr);
        fz_close_device(c, dev);
        fz_drop_device(c, dev);
        dev = nullptr;

        width = fz_pixmap_width(c, pix);
        height = fz_pixmap_height(c, pix);
        stride = fz_pixmap_stride(c, pix);
        unsigned char *samples = fz_pixmap_samples(c, pix);
        if (samples && width > 0 && height > 0) {
            buffer.resize(size_t(stride) * size_t(height));
            std::memcpy(buffer.data(), samples, buffer.size());
        }
    }
    fz_always(c) {
        if (dev)
            fz_drop_device(c, dev);
        if (pix)
            fz_drop_pixmap(c, pix);
        if (pagePtr)
            fz_drop_page(c, pagePtr);
    }
    fz_catch(c) {
        buffer.clear();
    }

    if (buffer.empty() || width <= 0 || height <= 0)
        return QImage();

    QImage image(width, height, QImage::Format_RGB888);
    for (int y = 0; y < height; ++y)
        std::memcpy(image.scanLine(y), buffer.data() + size_t(y) * stride, size_t(width * 3));
    result = image;
    return result;
}

QImage Document::renderThumbnail(int page, int targetWidth) const
{
    fz_rect bounds = pageBounds(page);
    const qreal w = qreal(bounds.x1 - bounds.x0);
    if (w <= 0)
        return QImage();
    const qreal zoom = qBound(0.01, qreal(targetWidth) / w, 8.0);
    return renderPage(page, zoom, 0);
}

PageText Document::extractText(int page) const
{
    fz_context *c = ctx();
    PageText out;

    fz_page *pagePtr = nullptr;
    fz_stext_page *stext = nullptr;

    fz_try(c) {
        pagePtr = fz_load_page(c, m_doc, page);
        fz_stext_options opts;
        std::memset(&opts, 0, sizeof(opts));
        opts.flags = FZ_STEXT_PRESERVE_LIGATURES | FZ_STEXT_PRESERVE_WHITESPACE;
        stext = fz_new_stext_page_from_page(c, pagePtr, &opts);

        for (fz_stext_block *block = stext->first_block; block; block = block->next) {
            if (block->type != FZ_STEXT_BLOCK_TEXT)
                continue;
            TextBlock outBlock;
            for (fz_stext_line *line = block->u.t.first_line; line; line = line->next) {
                TextLine outLine;
                for (fz_stext_char *ch = line->first_char; ch; ch = ch->next) {
                    TextChar outChar;
                    outChar.code = ch->c;
                    outChar.quad = qRect(ch->quad);
                    outLine.chars.push_back(outChar);
                }
                if (!outLine.chars.empty())
                    outBlock.lines.push_back(outLine);
            }
            if (!outBlock.lines.empty())
                out.blocks.push_back(outBlock);
        }
    }
    fz_always(c) {
        if (stext)
            fz_drop_stext_page(c, stext);
        if (pagePtr)
            fz_drop_page(c, pagePtr);
    }
    fz_catch(c) {
        out.blocks.clear();
    }
    return out;
}

QString TextLine::text() const
{
    QString s;
    for (const TextChar &ch : chars)
        s.append(QChar(ch.code));
    return s;
}

QRectF TextLine::boundingBox() const
{
    QRectF box;
    for (const TextChar &ch : chars)
        box = box.isNull() ? ch.quad : box.united(ch.quad);
    return box;
}

QString PageText::plainText() const
{
    QString s;
    for (const TextBlock &block : blocks) {
        for (const TextLine &line : block.lines) {
            s += line.text();
            s += QLatin1Char('\n');
        }
        s += QLatin1Char('\n');
    }
    return s;
}

PageHit Document::searchPage(int page, const QString &needle, int maxHits) const
{
    PageHit hit;
    hit.page = page;
    if (needle.isEmpty())
        return hit;

    fz_context *c = ctx();
    fz_try(c) {
        std::vector<fz_quad> quads((size_t)maxHits);
        const QByteArray utf8 = needle.toUtf8();
        const int found = fz_search_page_number(c, m_doc, page, utf8.constData(),
                                                nullptr, quads.data(), maxHits);
        for (int i = 0; i < found; ++i)
            hit.quads.push_back(qRect(quads[size_t(i)]));

        if (!hit.quads.empty()) {
            const PageText text = extractText(page);
            const QRectF first = hit.quads.front();
            for (const TextBlock &block : text.blocks) {
                bool done = false;
                for (const TextLine &line : block.lines) {
                    if (line.boundingBox().intersects(first)) {
                        hit.snippet = line.text().left(120);
                        done = true;
                        break;
                    }
                }
                if (done)
                    break;
            }
        }
    }
    fz_catch(c) {
        hit.quads.clear();
        hit.snippet.clear();
    }
    return hit;
}

void Document::convertOutline(const fz_outline *node, OutlineItem &parent) const
{
    fz_context *c = ctx();
    for (; node; node = node->next) {
        OutlineItem item;
        item.title = node->title ? QString::fromUtf8(node->title)
                                 : QStringLiteral("Untitled");
        if (node->page.chapter >= 0 && node->page.page >= 0)
            item.page = fz_page_number_from_location(c, m_doc, node->page);
        item.open = node->is_open != 0;
        if (node->down)
            convertOutline(node->down, item);
        parent.children.push_back(item);
    }
}

OutlineItem Document::loadOutline() const
{
    fz_context *c = ctx();
    OutlineItem root;

    fz_outline *outline = nullptr;
    fz_try(c)
        outline = fz_load_outline(c, m_doc);
    fz_always(c) {
        if (outline) {
            convertOutline(outline, root);
            fz_drop_outline(c, outline);
        }
    }
    fz_catch(c) {
        root.children.clear();
    }
    return root;
}

std::vector<Link> Document::loadLinks(int page) const
{
    fz_context *c = ctx();
    std::vector<Link> out;
    fz_page *pagePtr = nullptr;

    fz_try(c) {
        pagePtr = fz_load_page(c, m_doc, page);
        for (fz_link *link = fz_load_links(c, pagePtr); link; link = link->next) {
            Link outLink;
            outLink.rect = toQRect(link->rect);
            outLink.uri = link->uri ? QString::fromUtf8(link->uri) : QString();
            if (outLink.uri.startsWith(QLatin1Char('#'))) {
                float x = 0.0f, y = 0.0f;
                fz_location loc = fz_resolve_link(c, m_doc, link->uri, &x, &y);
                if (loc.chapter >= 0 || loc.page >= 0)
                    outLink.targetPage = fz_page_number_from_location(c, m_doc, loc);
                outLink.targetX = x;
                outLink.targetY = y;
            }
            out.push_back(outLink);
        }
    }
    fz_always(c) {
        if (pagePtr)
            fz_drop_page(c, pagePtr);
    }
    fz_catch(c) {
        out.clear();
    }
    return out;
}

QVariantMap Document::metadata() const
{
    fz_context *c = ctx();
    QVariantMap map;

    auto read = [&](const char *key) -> QString {
        char buf[256];
        buf[0] = '\0';
        fz_try(c)
            fz_lookup_metadata(c, m_doc, key, buf, int(sizeof(buf)));
        fz_catch(c)
            buf[0] = '\0';
        return QString::fromUtf8(buf);
    };

    map.insert(QStringLiteral("format"), read("format"));
    map.insert(QStringLiteral("title"), read("info:Title"));
    map.insert(QStringLiteral("author"), read("info:Author"));
    map.insert(QStringLiteral("subject"), read("info:Subject"));
    map.insert(QStringLiteral("keywords"), read("info:Keywords"));
    map.insert(QStringLiteral("creator"), read("info:Creator"));
    map.insert(QStringLiteral("producer"), read("info:Producer"));
    map.insert(QStringLiteral("encryption"), read("encryption"));
    map.insert(QStringLiteral("pages"), pageCount());
    return map;
}

bool Document::saveIncremental(QString *errorOut)
{
    if (!m_pdf) {
        if (errorOut)
            *errorOut = QStringLiteral("Only PDF documents can be saved.");
        return false;
    }
    fz_context *c = ctx();
    bool ok = false;
    fz_try(c) {
        pdf_write_options opts = pdf_default_write_options;
        opts.do_incremental = 1;
        const QByteArray path = QDir::toNativeSeparators(m_path).toLocal8Bit();
        pdf_save_document(c, m_pdf, path.constData(), &opts);
        m_modified = false;
        ok = true;
    }
    fz_catch(c) {
        if (errorOut)
            *errorOut = QString::fromUtf8(fz_caught_message(c));
    }
    return ok;
}

bool Document::saveAs(const QString &path, QString *errorOut)
{
    if (!m_pdf) {
        if (errorOut)
            *errorOut = QStringLiteral("Only PDF documents can be saved.");
        return false;
    }
    fz_context *c = ctx();
    bool ok = false;
    fz_try(c) {
        pdf_write_options opts = pdf_default_write_options;
        opts.do_compress = 1;
        opts.do_garbage = 2;
        const QByteArray encoded = QDir::toNativeSeparators(path).toLocal8Bit();
        pdf_save_document(c, m_pdf, encoded.constData(), &opts);
        m_path = path;
        m_modified = false;
        ok = true;
    }
    fz_catch(c) {
        if (errorOut)
            *errorOut = QString::fromUtf8(fz_caught_message(c));
    }
    return ok;
}

bool Document::savePagesTo(const std::vector<int> &pages, const QString &outPath, QString *errorOut) const
{
    if (!m_pdf) {
        if (errorOut)
            *errorOut = QStringLiteral("Only PDF documents support page operations.");
        return false;
    }
    fz_context *c = ctx();
    bool ok = false;
    pdf_document *dest = nullptr;

    fz_try(c) {
        dest = pdf_create_document(c);
        int at = 0;
        const int total = pdf_count_pages(c, m_pdf);
        for (int pageNumber : pages) {
            if (pageNumber < 0 || pageNumber >= total)
                continue;
            pdf_page *page = pdf_load_page(c, m_pdf, pageNumber);
            fz_try(c) {
                pdf_obj *grafted = pdf_graft_object(c, dest, page->obj);
                pdf_insert_page(c, dest, at++, grafted);
            }
            fz_always(c) {
                pdf_drop_page(c, page);
            }
            fz_catch(c)
                ;
        }

        pdf_write_options opts = pdf_default_write_options;
        opts.do_compress = 1;
        opts.do_garbage = 2;
        pdf_save_document(c, dest, QDir::toNativeSeparators(outPath).toLocal8Bit().constData(), &opts);
        ok = true;
    }
    fz_always(c) {
        if (dest)
            pdf_drop_document(c, dest);
    }
    fz_catch(c) {
        if (errorOut)
            *errorOut = QString::fromUtf8(fz_caught_message(c));
    }
    return ok;
}

bool Document::rotatePagesSaved(const std::vector<int> &pages, int deltaDegrees, QString *errorOut)
{
    if (!m_pdf) {
        if (errorOut)
            *errorOut = QStringLiteral("Only PDF documents support page rotation.");
        return false;
    }
    fz_context *c = ctx();
    bool ok = false;
    fz_try(c) {
        for (int pageNumber : pages) {
            pdf_page *page = pdf_load_page(c, m_pdf, pageNumber);
            fz_try(c) {
                const int current = pdf_dict_get_int(c, page->obj, PDF_NAME(Rotate));
                int next = (current + deltaDegrees) % 360;
                if (next < 0)
                    next += 360;
                pdf_dict_put_int(c, page->obj, PDF_NAME(Rotate), next);
                pdf_update_page(c, page);
            }
            fz_always(c) {
                pdf_drop_page(c, page);
            }
            fz_catch(c)
                ;
        }
        m_modified = true;
        ok = true;
    }
    fz_catch(c) {
        if (errorOut)
            *errorOut = QString::fromUtf8(fz_caught_message(c));
    }
    return ok;
}

bool Document::addAnnotation(AnnotationKind kind, int page,
                             const std::vector<QRectF> &quads,
                             const QString &text, const QColor &color,
                             QString *errorOut)
{
    if (!m_pdf) {
        if (errorOut)
            *errorOut = QStringLiteral("Only PDF documents support annotations.");
        return false;
    }
    fz_context *c = ctx();
    bool ok = false;
    fz_try(c) {
        pdf_page *pdfPage = pdf_load_page(c, m_pdf, page);
        fz_try(c) {
            enum pdf_annot_type type = PDF_ANNOT_HIGHLIGHT;
            switch (kind) {
            case AnnotationKind::Highlight: type = PDF_ANNOT_HIGHLIGHT; break;
            case AnnotationKind::Underline: type = PDF_ANNOT_UNDERLINE; break;
            case AnnotationKind::StrikeOut: type = PDF_ANNOT_STRIKE_OUT; break;
            case AnnotationKind::Squiggly:  type = PDF_ANNOT_SQUIGGLY; break;
            case AnnotationKind::StickyNote: type = PDF_ANNOT_TEXT; break;
            }

            pdf_annot *annot = pdf_create_annot(c, pdfPage, type);
            fz_try(c) {
                if (kind == AnnotationKind::StickyNote) {
                    fz_rect rect = toFzRect(quads.empty() ? QRectF(0, 0, 24, 24) : quads.front());
                    if (rect.x1 - rect.x0 < 20)
                        rect.x1 = rect.x0 + 20;
                    if (rect.y1 - rect.y0 < 20)
                        rect.y1 = rect.y0 + 20;
                    pdf_set_annot_rect(c, annot, rect);
                    if (!text.isEmpty())
                        pdf_set_annot_contents(c, annot, text.toUtf8().constData());
                } else {
                    std::vector<fz_quad> fzQuads;
                    fzQuads.reserve(quads.size());
                    for (const QRectF &r : quads)
                        fzQuads.push_back(fzQuad(r));
                    if (!fzQuads.empty())
                        pdf_set_annot_quad_points(c, annot, int(fzQuads.size()), fzQuads.data());
                    const float colorF[3] = { float(color.redF()), float(color.greenF()), float(color.blueF()) };
                    pdf_set_annot_color(c, annot, 3, colorF);
                }
                pdf_update_annot(c, annot);
                m_modified = true;
                ok = true;
            }
            fz_always(c) {
                pdf_drop_annot(c, annot);
            }
            fz_catch(c)
                ;
        }
        fz_always(c) {
            pdf_drop_page(c, pdfPage);
        }
        fz_catch(c)
            ;
    }
    fz_catch(c) {
        if (errorOut)
            *errorOut = QString::fromUtf8(fz_caught_message(c));
    }
    return ok;
}

Document *Document::mergedWith(const QStringList &paths, QString *errorOut) const
{
    if (!m_pdf) {
        if (errorOut)
            *errorOut = QStringLiteral("Only PDF documents can be merged.");
        return nullptr;
    }

    fz_context *c = ctx();
    const QString outPath = QDir::temp().absoluteFilePath(
        QStringLiteral("AcrobatX-merged-%1.pdf").arg(QDateTime::currentMSecsSinceEpoch()));
    bool ok = false;
    pdf_document *dest = nullptr;

    fz_try(c) {
        dest = pdf_create_document(c);
        int at = 0;

        auto copyPages = [&](pdf_document *src) {
            const int count = pdf_count_pages(c, src);
            for (int i = 0; i < count; ++i) {
                pdf_page *page = pdf_load_page(c, src, i);
                fz_try(c) {
                    pdf_obj *grafted = pdf_graft_object(c, dest, page->obj);
                    pdf_insert_page(c, dest, at++, grafted);
                }
                fz_always(c) {
                    pdf_drop_page(c, page);
                }
                fz_catch(c)
                    ;
            }
        };

        copyPages(m_pdf);
        for (const QString &p : paths) {
            fz_document *other = fz_open_document(c, QDir::toNativeSeparators(p).toLocal8Bit().constData());
            fz_try(c) {
                pdf_document *otherPdf = pdf_document_from_fz_document(c, other);
                if (!otherPdf)
                    fz_throw(c, FZ_ERROR_GENERIC, "not a PDF file: %s", p.toUtf8().constData());
                copyPages(otherPdf);
            }
            fz_always(c) {
                fz_drop_document(c, other);
            }
            fz_catch(c)
                ;
        }

        pdf_write_options opts = pdf_default_write_options;
        opts.do_compress = 1;
        opts.do_garbage = 2;
        pdf_save_document(c, dest, QDir::toNativeSeparators(outPath).toLocal8Bit().constData(), &opts);
        ok = true;
    }
    fz_always(c) {
        if (dest)
            pdf_drop_document(c, dest);
    }
    fz_catch(c) {
        ok = false;
        if (errorOut)
            *errorOut = QString::fromUtf8(fz_caught_message(c));
    }

    if (!ok)
        return nullptr;

    QString openError;
    Document *result = Document::open(outPath, &openError);
    if (!result && errorOut)
        *errorOut = openError;
    return result;
}

Document *Document::withPageList(const std::vector<int> &pages, QString *errorOut) const
{
    const QString outPath = QDir::temp().absoluteFilePath(
        QStringLiteral("AcrobatX-pages-%1.pdf").arg(QDateTime::currentMSecsSinceEpoch()));
    if (!savePagesTo(pages, outPath, errorOut))
        return nullptr;
    QString openError;
    Document *result = Document::open(outPath, &openError);
    if (!result && errorOut)
        *errorOut = openError;
    return result;
}

Document *Document::fromImages(const QStringList &imagePaths, QString *errorOut)
{
    fz_context *base = fz_new_context(nullptr, nullptr, 64 << 20);
    if (!base) {
        if (errorOut)
            *errorOut = QStringLiteral("Failed to initialize the PDF engine.");
        return nullptr;
    }

    const QString outPath = QDir::temp().absoluteFilePath(
        QStringLiteral("AcrobatX-images-%1.pdf").arg(QDateTime::currentMSecsSinceEpoch()));
    bool ok = false;
    pdf_document *dest = nullptr;

    fz_try(base) {
        fz_register_document_handlers(base);
        dest = pdf_create_document(base);
        for (const QString &p : imagePaths) {
            fz_image *image = fz_new_image_from_file(base, QDir::toNativeSeparators(p).toLocal8Bit().constData());
            fz_try(base) {
                const float w = float(image->w);
                const float h = float(image->h);

                pdf_obj *imageRef = pdf_add_image(base, dest, image);

                pdf_obj *resources = pdf_new_dict(base, dest, 1);
                pdf_obj *xobjects = pdf_new_dict(base, dest, 1);
                pdf_dict_puts_drop(base, xobjects, "Im0", pdf_keep_obj(base, imageRef));
                pdf_dict_puts_drop(base, resources, "XObject", xobjects);

                fz_buffer *contents = fz_new_buffer(base, 64);
                fz_append_printf(base, contents, "q %g 0 0 %g 0 0 cm /Im0 Do Q\n", w, h);

                fz_rect mediabox = { 0, 0, w, h };
                pdf_obj *page = pdf_add_page(base, dest, mediabox, 0, resources, contents);
                pdf_insert_page(base, dest, pdf_count_pages(base, dest), page);

                pdf_drop_obj(base, page);
                pdf_drop_obj(base, resources);
                pdf_drop_obj(base, imageRef);
                fz_drop_buffer(base, contents);
            }
            fz_always(base) {
                fz_drop_image(base, image);
            }
            fz_catch(base)
                ;
        }

        pdf_write_options opts = pdf_default_write_options;
        opts.do_compress = 1;
        pdf_save_document(base, dest, QDir::toNativeSeparators(outPath).toLocal8Bit().constData(), &opts);
        ok = true;
    }
    fz_always(base) {
        if (dest)
            pdf_drop_document(base, dest);
    }
    fz_catch(base) {
        ok = false;
        if (errorOut)
            *errorOut = QString::fromUtf8(fz_caught_message(base));
    }

    fz_drop_context(base);

    if (!ok)
        return nullptr;

    QString openError;
    Document *result = Document::open(outPath, &openError);
    if (!result && errorOut)
        *errorOut = openError;
    return result;
}

QRectF Document::qRect(const fz_quad &q)
{
    const fz_rect r = fz_rect_from_quad(q);
    return QRectF(r.x0, r.y0, r.x1 - r.x0, r.y1 - r.y0);
}

fz_quad Document::fzQuad(const QRectF &r)
{
    fz_quad q;
    q.ul = { float(r.left()), float(r.top()) };
    q.ur = { float(r.right()), float(r.top()) };
    q.ll = { float(r.left()), float(r.bottom()) };
    q.lr = { float(r.right()), float(r.bottom()) };
    return q;
}

QString Document::fileName() const
{
    return QFileInfo(m_path).fileName();
}

} // namespace pdf
