// Created for Deskflow Edges by Albert7519 on 2026-12-27.
// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "DisplayArrangement.h"
#include "common/I18N.h"

#include <QApplication>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QScreen>
#include <cmath>

using namespace deskflow::server;

namespace {
QString text(const char *en, const char *zh)
{
  return QString::fromUtf8(I18N::currentLanguage().startsWith("zh") ? zh : en);
}

QRectF bounds(const Display &d)
{
  return {double(d.x.begin), double(d.y.begin), double(d.x.end - d.x.begin), double(d.y.end - d.y.begin)};
}

// Vector waves mark each device without reading a desktop image. Cache just
// three small textures. Painting a drag frame needs no file I/O or resampling
// of the user's display.
QImage makeSurface(QColor base, QColor glow, QColor edge, double phase)
{
  QImage image(880, 560, QImage::Format_RGB32);
  image.fill(base);
  QPainter p(&image);
  p.setRenderHint(QPainter::Antialiasing);
  p.scale(8.8, 5.6);
  QRadialGradient mist(QPointF(89, 73), 81);
  mist.setColorAt(0, glow);
  mist.setColorAt(1, base);
  p.fillRect(QRectF(0, 0, 100, 100), mist);
  for (int layer : {0,1}) {
    for (int i = 0; i <= 56; ++i) {
      const double t = i / 56.0;
      const double x = layer ? 1 - t : t;
      QPainterPath wave;
      wave.moveTo(-5, 92 + phase * 6 - layer * 19 + 37 * t);
      wave.cubicTo(29, 81 - 31*x + layer*22, 47 + phase*3, 126 - 67*t,
                   105, 17 + phase*8 + 74*t + layer*8);
      QColor c = edge;
      c.setAlpha(int((layer ? 50 : 112) * std::pow(1-t, 1.3)));
      p.setPen(QPen(c, i == 0 ? .46 : .20));
      p.drawPath(wave);
    }
  }
  return image;
}

const QImage &surface(DisplayCanvas::Screen screen)
{
  static const std::array<QImage, 3> art = {
      makeSurface("#162345", "#345bcd", "#96ddff", 0),
      makeSurface("#0a333e", "#0c8892", "#8cffe9", 1.9),
      makeSurface("#33204e", "#7950ca", "#ffb7ff", -.9)
  };
  return art.at(screen);
}

void connection(QPainter &p, QPointF point, bool vertical, bool online, bool compact)
{
  p.save();
  p.translate(point);
  if (vertical)
    p.rotate(90);
  if (compact)
    p.scale(.84, .84);
  p.setPen(QPen(QColor(0, 0, 0, 60), 1));
  p.setBrush(online ? QColor("#ccf5ff") : QColor("#c4c9d6"));
  p.drawRoundedRect(QRectF(-12, -8, 24, 16), 8, 8);
  p.setPen(QPen(QColor("#122840"), 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
  p.drawLine(-6, 0, 6, 0);
  for (int s : {-1, 1}) {
    p.drawLine(6*s, 0, 3*s, -3);
    p.drawLine(6*s, 0, 3*s, 3);
  }
  p.restore();
}
} // namespace

QPoint DisplayArrangement::origin() const
{
  return {right() ? main.width() : -other.width(), top() ? cut : cut - other.height()};
}

int DisplayArrangement::boundedCut(int proposed, int snap) const
{
  const int height = main.height();
  const int margin = std::max(1, qRound(height * .10));
  int nearest = proposed;
  int distance = snap + 1;
  // The middle, thirds and flush alignment of the two local displays.
  for (int stop : {height / 2, height / 3, (2 * height) / 3, top() ? height - other.height() : other.height()}) {
    if (std::abs(stop - proposed) < distance) {
      nearest = stop;
      distance = std::abs(stop - proposed);
    }
  }
  return std::clamp(nearest, margin, height - margin);
}

std::array<QRectF, 3> DisplayArrangement::screens() const
{
  // Keep a screen-shaped client tile as the usable edge changes. Only the
  // portion touching the main screen forms a link. Deskflow maps its full range.
  const int height = std::max(qRound(other.width() * 0.625), top() ? cut : main.height() - cut);
  return {QRectF(QPoint(), main), QRectF(origin(), other),
          QRectF(origin().x(), top() ? cut - height : cut, other.width(), height)};
}

DisplayCanvas::DisplayCanvas(QWidget *parent, bool editable) : QWidget(parent), m_editor(editable)
{
  setMinimumSize(editable ? QSize(460, 255) : QSize(360, 156));
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  setAccessibleName(text("Display arrangement", "屏幕排列"));
  setMouseTracking(true);
  if (editable) {
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleDescription(text("Drag a display, or use the arrow keys. Home centers the split.",
                                  "拖动屏幕或按方向键微调。按 Home 键均分。"));
  }
}

void DisplayCanvas::showArrangement(
    DisplayArrangement layout, const QString &name, const QString &otherName, const QString &peer, bool online
)
{
  m_layout = layout;
  m_name = name;
  m_otherName = otherName;
  m_peer = peer;
  m_online = online;
  m_grid = {};
  m_plan.reset();
  setCursor(m_editor ? Qt::ArrowCursor : Qt::PointingHandCursor);
  notify();
}

void DisplayCanvas::showGrid(const DisplayEdges &geometry, const QString &corner, const QString &peer, bool online)
{
  m_grid = geometry;
  m_layout = {};
  m_plan = geometry.plan(corner.toStdString());
  m_peer = peer;
  m_online = online;
  unsetCursor();
  update();
}

QRectF DisplayCanvas::View::map(QRectF r) const
{
  return {r.topLeft() * scale + offset, r.size() * scale};
}

DisplayCanvas::View DisplayCanvas::view() const
{
  QRectF world;
  if (m_layout.main.isValid()) {
    for (auto frame : m_layout.screens())
      world |= frame;
  } else {
    for (const auto &d : m_grid.displays)
      world |= bounds(d);
    if (m_plan)
      world |= bounds(m_plan->peer);
  }
  if (world.isEmpty())
    return {1, {}};
  const int margin = m_editor ? 31 : 14;
  const qreal scale = std::min((width() - 2 * margin) / world.width(), (height() - 2 * margin) / world.height());
  if (m_drag == None) {
    QPointF offset = QRectF(rect()).center() - world.center() * scale;
    if (m_editor && m_layout.main.isValid()) {
      // Keep the main screen fixed as far as the canvas allows.
      const auto anchor = height() * .5 - m_layout.main.height() * .5 * scale;
      const auto space = std::max(0.0, (height() - world.height() * scale) * .5 - 10);
      offset.setY(std::clamp(anchor, offset.y() - space, offset.y() + space));
    }
    return {scale, offset};
  }

  // Preserve the grabbed pixel while dragging. Recenter only on release.
  auto result = m_initialView;
  if (m_layout.right() != m_start.right())
    result.offset.setX(width() * .5 - world.center().x() * result.scale);
  if (m_drag == Main)
    result.offset.ry() -= (m_layout.cut - m_start.cut) * result.scale;
  const auto box = result.map(world);
  if (box.top() < 10)
    result.offset.ry() += 10 - box.top();
  else if (box.bottom() > height() - 10)
    result.offset.ry() -= box.bottom() - (height() - 10);
  return result;
}

QRectF DisplayCanvas::screenRect(Screen screen) const
{
  if (!m_layout.main.isValid() || screen == None)
    return {};
  return view().map(m_layout.screens().at(screen));
}

void DisplayCanvas::drawScreen(QPainter &p, QRectF box, Screen screen, const QString &name, bool active) const
{
  if (box.width() < 12 || box.height() < 12)
    return;
  p.save();
  const bool peer = screen == Peer;
  const auto frame = box.adjusted(2, 2, -2, -2);
  const qreal radius = m_editor ? 9 : 6;
  QPainterPath clip;
  clip.addRoundedRect(frame, radius, radius);
  p.setPen(Qt::NoPen);
  for (int i = 1; i <= 5; ++i) {
    const qreal spread = i * (active ? 1.25 : .7);
    p.setBrush(QColor(0, 0, 0, active ? 14 : 8));
    p.drawRoundedRect(frame.adjusted(-spread, -spread / 3, spread, spread * 1.4), radius + spread, radius + spread);
  }
  p.save();
  p.setClipPath(clip);
  p.drawImage(frame, surface(screen));
  if (peer && !m_online)
    p.fillRect(frame, QColor(20, 22, 35, 115));
  if (frame.width() > 45 && frame.height() > 18) {
    const bool large = m_editor && frame.width() > 138 && frame.height() > 73;
    const int inset = large ? 16 : 10;
    const int w = std::max(1, int(frame.width() - 2 * inset));
    const auto x = frame.left() + inset;
    const auto y = frame.top() + inset;
    auto f = font();
    f.setPixelSize(large ? 15 : 12);
    f.setWeight(QFont::DemiBold);
    p.setFont(f);
    p.setPen(Qt::white);
    const auto align = Qt::AlignVCenter | Qt::AlignLeft;
    const qreal top = frame.height() < 42 ? frame.center().y() - 10 : y - 3;
    p.drawText(QRectF(x, top, w, 20), align, p.fontMetrics().elidedText(name, Qt::ElideMiddle, w));
    if (frame.height() >= 55) {
      f.setPixelSize(large ? 12 : 10);
      f.setWeight(QFont::Normal);
      p.setFont(f);
      QString detail;
      if (peer) {
        detail = m_online ? text("Connected", "已连接") : text("Offline", "离线");
        p.setPen(Qt::NoPen);
        p.setBrush(m_online ? QColor("#66f4bb") : QColor("#c9cfdd"));
        p.drawEllipse(QPointF(x + 3, top + (large ? 31 : 27)), 3, 3);
      } else if (screen == Main) {
        detail = text("Main display", "主显示器");
      } else {
        detail = text("Extended display", "扩展显示器");
      }
      p.setPen(QColor(239,245,255,198));
      p.drawText(QRectF(x + (peer ? 11 : 0), top + (large ? 22 : 18), w, 18), align,
                 p.fontMetrics().elidedText(detail, Qt::ElideRight, w));
    }
  }
  p.restore();
  p.setBrush(Qt::NoBrush);
  p.setPen(QPen(active ? QColor("#a4eaff") : QColor(206,222,255,95), active ? 2 : 1));
  p.drawPath(clip);
  p.restore();
}

void DisplayCanvas::paintEvent(QPaintEvent *)
{
  QPainter p(this);
  p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
  const bool dark = palette().window().color().lightness() < 128;
  p.setPen(Qt::NoPen);
  p.setBrush(dark ? QColor("#15171e") : QColor("#edf0f6"));
  p.drawRoundedRect(QRectF(rect()), 13, 13);
  p.setBrush(dark ? QColor(180,196,228,42) : QColor(71,89,124,41));
  for (int x = width() / 2 % 16 + 8; x < width()-7; x += 16) {
    for (int y = height() / 2 % 16 + 8; y < height()-7; y += 16)
      p.drawEllipse(QPointF(x,y), .76, .76);
  }
  if (!m_layout.main.isValid()) {
    for (const auto &d : m_grid.displays) {
      const auto box = bounds(d);
      auto name = text("Mac display", "Mac 屏幕");
      for (auto *s : QGuiApplication::screens()) {
        if (s->geometry().topLeft() == box.topLeft())
          name = s->name();
      }
      drawScreen(p, view().map(box), box.topLeft().isNull() ? Main : Other, name, false);
    }
    if (m_plan)
      drawScreen(p, view().map(bounds(m_plan->peer)), Peer, m_peer, false);
    return;
  }

  const auto selected = m_drag != None ? m_drag : m_hover;
  auto draw = [&](Screen screen) {
    const auto name = screen == Main ? m_name : (screen == Peer ? m_peer : m_otherName);
    drawScreen(p, screenRect(screen), screen, name, m_editor && screen == selected);
  };
  for (auto screen : {Main, Other, Peer}) {
    if (screen != selected)
      draw(screen);
  }
  if (selected != None)
    draw(selected);

  const auto main = screenRect(Main);
  const auto peer = screenRect(Peer);
  const auto shared = main.intersected(QRectF(main.x(), peer.y(), main.width(), peer.height()));
  const qreal x = m_layout.right() ? main.right() : main.left();
  const qreal y = m_layout.top() ? peer.bottom() : peer.top();
  if (m_drag != None) {
    p.setPen(QPen(QColor("#b3edff"), 1.2, Qt::DashLine));
    p.drawLine(QPointF(main.left(), y), QPointF(main.right(), y));
    p.setPen(QPen(QColor("#152243"), 1.4));
    p.setBrush(QColor("#d4f7ff"));
    p.drawEllipse(QPointF(x, y), 4, 4);
  }
  if (shared.height() > 9)
    connection(p, {x, shared.center().y()}, false, m_online, !m_editor);
  connection(p, {peer.center().x(), y}, true, m_online, !m_editor);
}

DisplayCanvas::Screen DisplayCanvas::hit(QPointF point) const
{
  for (auto screen : {Main, Other, Peer}) {
    if (screenRect(screen).contains(point))
      return screen;
  }
  return None;
}

void DisplayCanvas::hover(Screen screen)
{
  if (m_hover == screen)
    return;
  m_hover = screen;
  setCursor(screen == None ? Qt::ArrowCursor : Qt::OpenHandCursor);
  update();
}

void DisplayCanvas::mousePressEvent(QMouseEvent *e)
{
  if (e->button() != Qt::LeftButton || !m_layout.main.isValid())
    return;
  if (!m_editor)
    return;
  const auto screen = hit(e->position());
  if (screen == None)
    return;
  m_initialView = view();
  m_start = m_layout;
  m_press = e->position();
  m_drag = m_selected = screen;
  m_moved = false;
  setCursor(Qt::ClosedHandCursor);
  update();
}

void DisplayCanvas::drag(QPointF point, Qt::KeyboardModifiers mods)
{
  const auto delta = point - m_press;
  if (!m_moved && delta.manhattanLength() < 2)
    return;
  m_moved = true;
  const int height = m_start.main.height();
  const auto main = m_initialView.map(m_start.screens().at(Main));
  const qreal scale = m_initialView.scale;
  int cut = m_start.cut + qRound(delta.y() / scale) * (m_drag == Main ? -1 : 1);

  // Drag the side column across the main display to flip sides. A deliberate
  // overshoot past the far edge exchanges the upper and lower screens.
  if (m_drag != Main) {
    const auto x = point.x() - main.center().x();
    if (std::abs(x) > 10)
      m_layout.corner[1] = x > 0 ? 'E' : 'W';
    const bool upper = (m_drag == Peer) == m_start.top();
    const int beyond = qRound(23 / scale);
    const bool swap = upper ? cut > height + beyond : cut < -beyond;
    m_layout.corner[0] = m_start.top() != swap ? 'N' : 'S';
    if (swap)
      cut = height - m_start.cut;
  }
  const int snap = mods.testFlag(Qt::AltModifier) ? 0 : qRound(4 / scale);
  m_layout.cut = m_layout.boundedCut(cut, snap);
  notify();
}

void DisplayCanvas::mouseMoveEvent(QMouseEvent *e)
{
  if (!m_editor)
    return;
  if (m_drag != None)
    drag(e->position(), e->modifiers());
  else
    hover(hit(e->position()));
}

void DisplayCanvas::mouseReleaseEvent(QMouseEvent *e)
{
  if (e->button() != Qt::LeftButton)
    return;
  if (!m_editor && m_layout.main.isValid() && rect().contains(e->position().toPoint()) && edit) {
    edit();
    return;
  }
  if (m_drag == None)
    return;
  drag(e->position(), e->modifiers());
  finish(false);
  hover(hit(e->position()));
}

void DisplayCanvas::leaveEvent(QEvent *)
{
  if (m_editor && m_drag == None)
    hover(None);
}

void DisplayCanvas::finish(bool cancel)
{
  if (cancel)
    m_layout = m_start;
  m_drag = m_hover = None;
  setCursor(Qt::ArrowCursor);
  notify();
}

void DisplayCanvas::keyPressEvent(QKeyEvent *e)
{
  if (!m_editor || !m_layout.main.isValid())
    return QWidget::keyPressEvent(e);
  if (m_drag != None) {
    if (e->key() == Qt::Key_Escape)
      finish(true);
    return;
  }
  const int step = e->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1;
  if (e->key() == Qt::Key_Home)
    return centerSplit();
  if (e->key() == Qt::Key_Up || e->key() == Qt::Key_Down) {
    const auto direction = e->key() == Qt::Key_Up ? -1 : 1;
    m_layout.cut = m_layout.boundedCut(m_layout.cut + direction * (m_selected == Main ? -step : step), 0);
  } else if (e->key() == Qt::Key_Left || e->key() == Qt::Key_Right) {
    m_layout.corner[1] = (e->key() == Qt::Key_Right) != (m_selected == Main) ? 'E' : 'W';
  } else {
    return QWidget::keyPressEvent(e);
  }
  notify();
}

void DisplayCanvas::centerSplit()
{
  if (!m_layout.main.isValid())
    return;
  m_layout.cut = m_layout.main.height() / 2;
  notify();
}

void DisplayCanvas::notify()
{
  update();
  if (changed)
    changed();
}
