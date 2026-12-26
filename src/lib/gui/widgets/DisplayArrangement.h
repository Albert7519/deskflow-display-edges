// Created for Deskflow Edges by Albert7519 on 2026-12-27.
// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#pragma once

#include "common/DisplayEdges.h"
#include <QWidget>
#include <array>
#include <functional>

// All coordinates are logical display points. cut is always measured from
// the top, so dragging down consistently moves the seam down in every corner.
struct DisplayArrangement
{
  QSize main;
  QSize other;
  QString corner;
  int cut = 0;
  bool top() const { return corner.startsWith('N'); }
  bool right() const { return corner.endsWith('E'); }
  int share() const { return qRound(100.0 * (top() ? cut : main.height() - cut) / main.height()); }
  QPoint origin() const;
  int boundedCut(int proposed, int snap) const;
  std::array<QRectF, 3> screens() const;
};

class DisplayCanvas final : public QWidget
{
  Q_OBJECT

public:
  enum Screen { Main, Other, Peer, None };
  explicit DisplayCanvas(QWidget *parent, bool editable);
  void showArrangement(DisplayArrangement layout, const QString &name, const QString &otherName, const QString &peer, bool online);
  void showGrid(const deskflow::server::DisplayEdges &geometry, const QString &corner, const QString &peer, bool online);
  DisplayArrangement arrangement() const { return m_layout; }
  void centerSplit();
  QRectF screenRect(Screen screen) const;
  std::function<void()> changed;
  std::function<void()> edit;

protected:
  void paintEvent(QPaintEvent *) override;
  void mousePressEvent(QMouseEvent *) override;
  void mouseMoveEvent(QMouseEvent *) override;
  void mouseReleaseEvent(QMouseEvent *) override;
  void leaveEvent(QEvent *) override;
  void keyPressEvent(QKeyEvent *) override;

private:
  struct View {
    qreal scale;
    QPointF offset;
    QRectF map(QRectF r) const;
  };
  View view() const;
  Screen hit(QPointF point) const;
  void hover(Screen target);
  void drag(QPointF point, Qt::KeyboardModifiers modifiers);
  void finish(bool cancel);
  void notify();
  void drawScreen(QPainter &p, QRectF bounds, Screen screen, const QString &name, bool active) const;

  DisplayArrangement m_layout, m_start;
  deskflow::server::DisplayEdges m_grid;
  std::optional<deskflow::server::CornerPlan> m_plan;
  QString m_name, m_otherName, m_peer;
  bool m_online = false;
  const bool m_editor;
  Screen m_drag = None, m_hover = None, m_selected = Other;
  QPointF m_press;
  View m_initialView{};
  bool m_moved = false;
};
