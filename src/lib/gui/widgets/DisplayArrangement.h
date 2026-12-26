// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#pragma once
#include "common/ScreenLayout.h"
#include <QWidget>
#include <functional>

class DisplayCanvas final : public QWidget
{
  Q_OBJECT
  using Layout = deskflow::server::ScreenLayout;
public:
  explicit DisplayCanvas(QWidget *parent, bool editable);
  void showLayout(Layout layout, const QStringList &names, const QStringList &online);
  const Layout &arrangement() const { return m_layout; }
  QRectF screenRect(int index) const;
  int selected() const { return m_selected; }
  bool canUndo() const { return !m_undo.empty(); }
  bool canRedo() const { return !m_redo.empty(); }
  bool dragging() const { return m_drag >= 0; }
  void undo();
  void redo();
  void reset();
  void lineUp(bool vertical);
  void setZoom(int percent);
  std::function<void()> changed;
  std::function<void()> edit;

protected:
  void paintEvent(QPaintEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void leaveEvent(QEvent *) override;
  void keyPressEvent(QKeyEvent *) override;
  bool focusNextPrevChild(bool next) override;

private:
  struct View {
    qreal scale;
    QPointF offset;
    QRectF map(QRectF r) const { return {offset + r.topLeft() * scale, r.size() * scale}; }
  };
  View view() const;
  int hit(QPointF point) const;
  std::optional<deskflow::server::Contact> boundary(QPointF point) const;
  void shiftBoundary(QPoint delta, int threshold);
  std::optional<deskflow::server::Contact> m_boundary;
  int m_zoom = 100;
  int grip(QPointF point) const;
  void drag(QPointF point, Qt::KeyboardModifiers modifiers);
  void finish(bool cancel);
  void remember(const Layout &before);
  void notify();
  void drawScreen(QPainter &p, QRectF bounds, int index, bool active) const;

  Layout m_layout, m_start, m_initial;
  QList<Layout> m_undo, m_redo;
  QStringList m_names, m_online;
  const bool m_editor;
  int m_drag = -1, m_hover = -1, m_selected = -1, m_handle = -1;
  QPointF m_press;
  View m_initialView{};
  bool m_moved = false;
};
