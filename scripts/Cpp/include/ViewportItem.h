#pragma once

#include <QImage>
#include <QMutex>
#include <QQuickFramebufferObject>
#include <QString>

class ViewerController;

class ViewportItem : public QQuickFramebufferObject {
    Q_OBJECT
    Q_PROPERTY(ViewerController* controller READ controller WRITE setController NOTIFY controllerChanged)

public:
    struct CaptureRequest {
        bool pending = false;
        QString savePath;
        bool copyToClipboard = false;
        bool transparentBg = false;
    };

    explicit ViewportItem(QQuickItem* parent = nullptr);

    QQuickFramebufferObject::Renderer* createRenderer() const override;

    ViewerController* controller() const { return m_controller; }
    void setController(ViewerController* ctrl);

    CaptureRequest takePendingCapture();
    void deliverCapturedImage(const QImage& img, const QString& savePath, bool copyToClipboard);

signals:
    void controllerChanged();

private slots:
    void onScreenshotRequested(const QString& savePath, bool copyToClipboard, bool transparentBg);

private:
    ViewerController* m_controller = nullptr;
    mutable QMutex m_captureMutex;
    CaptureRequest m_pendingCapture;
};
