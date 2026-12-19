#pragma once

#include <QQuickFramebufferObject>

class ViewerController;

class ViewportItem : public QQuickFramebufferObject {
    Q_OBJECT
    Q_PROPERTY(ViewerController* controller READ controller WRITE setController NOTIFY controllerChanged)

public:
    explicit ViewportItem(QQuickItem* parent = nullptr);

    QQuickFramebufferObject::Renderer* createRenderer() const override;

    ViewerController* controller() const { return m_controller; }
    void setController(ViewerController* ctrl);

signals:
    void controllerChanged();

private:
    ViewerController* m_controller = nullptr;
};
