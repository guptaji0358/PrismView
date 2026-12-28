#pragma once

#include <QIcon>
#include <QImage>
#include <QQuickImageProvider>
#include <QString>

// Serves the PrismView file-type icons (the same .ico files registered for file
// associations) to QML as image://fileicon/<ext>. Unknown extensions return an
// empty image, so QML can fall back to a text badge.
class FileIconProvider : public QQuickImageProvider {
public:
    FileIconProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}

    QImage requestImage(const QString& id, QSize* size, const QSize& requestedSize) override {
        const QString ext = id.toLower();
        const QString path = QStringLiteral(":/filetypes/prismview_%1.ico").arg(ext);
        const QIcon icon(path);
        const int px = requestedSize.isValid() && requestedSize.width() > 0 ? requestedSize.width() : 64;
        QImage image = icon.isNull() ? QImage() : icon.pixmap(px, px).toImage();
        if (size) *size = image.size();
        return image;
    }
};
