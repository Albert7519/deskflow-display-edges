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
#include <array>
#include <QKeySequence>
#include <cmath>

using namespace deskflow::server;

namespace {
QString text(const char *en, const char *zh)
{
  return QString::fromUtf8(I18N::currentLanguage().startsWith("zh") ? zh : en);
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

const QImage &surface(int screen)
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

DisplayCanvas::DisplayCanvas(QWidget *parent, bool editable) : QWidget(parent), m_editor(editable)
{
  setMinimumSize(editable ? QSize(480, 290) : QSize(348, 156));
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  setAccessibleName(text("Display arrangement", "屏幕排列"));
  setMouseTracking(true);
  setFocusPolicy(editable ? Qt::StrongFocus : Qt::NoFocus);
  setCursor(editable ? Qt::ArrowCursor : Qt::PointingHandCursor);
}

void DisplayCanvas::showLayout(Layout layout, const QStringList &names, const QStringList &online)
{
  m_layout = m_initial = std::move(layout);
  m_names = names;
  m_online = online;
  m_undo.clear();
  m_redo.clear();
  m_hover = m_drag = m_selected = -1;
  if (m_editor && !m_layout.tiles.isEmpty())
    m_selected = m_layout.tiles.size() - 1;
  notify();
}

DisplayCanvas::View DisplayCanvas::view() const
{
  if (dragging())
    return m_initialView;
  const QRectF b(m_layout.bounds());
  if (!b.isValid())
    return {1, {}};
  const auto scale = .01 * m_zoom * std::min((width() - (m_editor ? 108. : 52.)) / b.width(),
                              (height() - (m_editor ? 88. : 32.)) / b.height());
  return {scale, QPointF(width() / 2., height() / 2.) - b.center() * scale};
}

QRectF DisplayCanvas::screenRect(int index) const
{
  return view().map(m_layout.tiles.at(index).box);
}

static std::array<QPointF, 4> handles(QRectF box)
{
  box.adjust(3, 3, -3, -3);
  return {box.topLeft(), box.topRight(), box.bottomLeft(), box.bottomRight()};
}

void DisplayCanvas::drawScreen(QPainter &p, QRectF box, int index, bool active) const
{
  const auto &tile = m_layout.tiles.at(index);
  const auto name = m_names.value(index);
  const bool peer = !tile.local();
  const bool online = m_online.contains(tile.peer);
  const int screen = peer ? 2 : index == 0 ? 0 : 1;
  if (box.width() < 12 || box.height() < 12)
    return;
  p.save();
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
  if (peer && !online)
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
        detail = online ? text("Connected", "已连接") : text("Offline", "离线");
        p.setPen(Qt::NoPen);
        p.setBrush(online ? QColor("#66f4bb") : QColor("#c9cfdd"));
        p.drawEllipse(QPointF(x + 3, top + (large ? 31 : 27)), 3, 3);
      } else if (screen == 0) {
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
  const auto transform = view();
  const auto &tiles = m_layout.tiles;
  p.setClipRect(rect());
  for (int i = 0; i < tiles.size(); ++i) {
    if (m_drag != i)
      drawScreen(p, transform.map(tiles[i].box), i, i == m_selected || i == m_hover);
  }
  if (dragging())
    drawScreen(p, screenRect(m_drag), m_drag, true);

  for (const auto &e : m_layout.contacts()) {
    const auto &a = tiles[e.from], &b = tiles[e.to];
    if (e.from > e.to || a.peer == b.peer)
      continue;
    const bool online = (a.local() || m_online.contains(a.peer)) && (b.local() || m_online.contains(b.peer));
    const auto box = transform.map(a.box);
    const qreal x = e.normal.x() > 0 ? box.right() : box.left();
    const qreal y = e.normal.y() > 0 ? box.bottom() : box.top();
    auto point = [&](qreal t) {
      return e.vertical() ? QPointF(x, transform.offset.y() + t * transform.scale)
                          : QPointF(transform.offset.x() + t * transform.scale, y);
    };
    p.setPen(QPen(online ? QColor("#8edfec") : QColor("#a7adbc"), m_editor ? 2.4 : 1.6, Qt::SolidLine, Qt::RoundCap));
    p.drawLine(point(e.low), point(e.high));
    if ((e.high - e.low) * transform.scale > 22.)
      connection(p, point((e.low + e.high) * .5), !e.vertical(), online, !m_editor);
  }
  if (!m_editor)
    return;
  for (int i = 0; i < tiles.size(); ++i) {
    for (int j = 0; j < i; ++j) {
      auto overlap = tiles[i].box.intersected(tiles[j].box);
      if (!overlap.isEmpty())
        p.fillRect(transform.map(overlap), QColor(255, 72, 74, 120));
    }
  }
  if (m_selected >= 0) {
    const auto box = screenRect(m_selected);
    if (!tiles[m_selected].local()) {
      p.setBrush(QColor("#ffffff"));
      p.setPen(QPen(QColor("#41527a"), 1));
      for (auto point : handles(box))
        p.drawEllipse(point, 4, 4);
    }
    if (dragging()) {
      const auto &r = tiles[m_selected].box;
      for (int i = 0; i < tiles.size(); ++i) {
        if (i == m_selected)
          continue;
        const auto &other = tiles[i].box;
        p.setPen(QPen(QColor(dark ? "#bcdeff" : "#3474a6"), 1, Qt::DashLine));
        if (!m_boundary || m_boundary->vertical()) {
          for (int v : {r.x(), r.x() + r.width()}) {
            if (v == other.x() || v == other.x() + other.width()) {
              const auto a = transform.offset.x() + v * transform.scale;
              p.drawLine(QPointF(a, 6), QPointF(a, height() - 6));
            }
          }
        }
        if (m_boundary && m_boundary->vertical())
          continue;
        for (int v : {r.y(), r.y() + r.height()}) {
          if (v == other.y() || v == other.y() + other.height()) {
            const auto a = transform.offset.y() + v * transform.scale;
            p.drawLine(QPointF(6, a), QPointF(width() - 6, a));
          }
        }
      }
    }
  }
}

void DisplayCanvas::setZoom(int percent)
{
  m_zoom = std::clamp(percent, 35, 100);
  update();
}

std::optional<Contact> DisplayCanvas::boundary(QPointF point) const
{
  const auto v = view();
  for (const auto &e : m_layout.contacts()) {
    const auto &a = m_layout.tiles.at(e.from);
    const auto &b = m_layout.tiles.at(e.to);
    if (e.from > e.to || a.peer == b.peer || (e.high - e.low) * v.scale <= 22)
      continue;
    const auto r = v.map(a.box);
    const auto mid = (e.low + e.high) * v.scale * .5;
    const auto center = e.vertical() ? QPointF(e.normal.x() > 0 ? r.right() : r.left(), v.offset.y() + mid)
                                     : QPointF(v.offset.x() + mid, e.normal.y() > 0 ? r.bottom() : r.top());
    if ((point - center).manhattanLength() < 15)
      return e;
  }
  return {};
}

// Slide a shared border as one edit. A remote mapping can stretch, while
// physical displays keep their dimensions and only change position.
void DisplayCanvas::shiftBoundary(QPoint delta, int threshold)
{
  const auto &e = *m_boundary;
  const bool x = e.vertical();
  const int sign = x ? e.normal.x() : e.normal.y();
  const auto first = m_start.tiles.at(e.from).box;
  const int base = x ? (sign > 0 ? first.right() + 1 : first.left())
                     : (sign > 0 ? first.bottom() + 1 : first.top());
  int shift = x ? delta.x() : delta.y();
  int best = threshold + 1;
  const int raw = shift;
  for (const auto &tile : m_start.tiles) {
    const int lo = x ? tile.box.left() : tile.box.top();
    const int size = x ? tile.box.width() : tile.box.height();
    for (int mark : {lo, lo + size / 3, lo + size / 2, lo + size * 2 / 3, lo + size}) {
      const int distance = std::abs(mark - base - raw);
      if (distance < best) {
        best = distance;
        shift = mark - base;
      }
    }
  }
  m_layout = m_start;
  for (int index : {e.from, e.to}) {
    const auto &t = m_start.tiles.at(index);
    if (t.local())
      continue;
    const int length = x ? t.box.width() : t.box.height();
    const int limit = std::max(0, length - 160);
    shift = ((index == e.from ? sign : -sign) > 0) ? std::max(shift, -limit) : std::min(shift, limit);
  }
  for (int index : {e.from, e.to}) {
    auto &t = m_layout.tiles[index];
    const bool far = (index == e.from ? sign : -sign) > 0;
    if (t.local())
      t.box.translate(x ? shift : 0, x ? 0 : shift);
    else if (x)
      t.box.adjust(far ? 0 : shift, 0, far ? shift : 0, 0);
    else
      t.box.adjust(0, far ? 0 : shift, 0, far ? shift : 0);
  }
}

int DisplayCanvas::hit(QPointF pos) const
{
  if (m_selected >= 0 && screenRect(m_selected).contains(pos))
    return m_selected;
  for (int i = m_layout.tiles.size() - 1; i >= 0; --i)
    if (screenRect(i).contains(pos))
      return i;
  return -1;
}

int DisplayCanvas::grip(QPointF point) const
{
  if (m_selected < 0 || m_layout.tiles.at(m_selected).local())
    return -1;
  int i = 0;
  for (const auto &corner : handles(screenRect(m_selected))) {
    if ((corner - point).manhattanLength() < 12)
      return i;
    ++i;
  }
  return -1;
}

void DisplayCanvas::mousePressEvent(QMouseEvent *e)
{
  if (e->button() != Qt::LeftButton || dragging())
    return;
  if (!m_editor) {
    if (edit)
      edit();
    return;
  }
  m_handle = grip(e->position());
  m_boundary = m_handle < 0 ? boundary(e->position()) : std::nullopt;
  if (m_boundary)
    m_selected = m_layout.tiles.at(m_boundary->from).local() ? m_boundary->to : m_boundary->from;
  else if (m_handle == -1)
    m_selected = hit(e->position());
  if (m_selected >= 0) {
    m_initialView = view();
    m_start = m_layout;
    m_press = e->position();
    m_drag = m_selected;
    m_moved = false;
    if (m_handle < 0 && !m_boundary)
      setCursor(Qt::ClosedHandCursor);
  }
  notify();
}

void DisplayCanvas::mouseMoveEvent(QMouseEvent *e)
{
  if (!m_editor)
    return;
  if (dragging()) {
    drag(e->position(), e->modifiers());
    return;
  }
  const int h = grip(e->position());
  if (const auto edge = boundary(e->position()); h < 0 && edge) {
    setCursor(edge->vertical() ? Qt::SplitHCursor : Qt::SplitVCursor);
    return;
  }
  m_hover = hit(e->position());
  setCursor(h >= 0 ? (h == 0 || h == 3 ? Qt::SizeFDiagCursor : Qt::SizeBDiagCursor)
                   : m_hover >= 0 ? Qt::OpenHandCursor : Qt::ArrowCursor);
  update();
}

void DisplayCanvas::drag(QPointF pos, Qt::KeyboardModifiers mods)
{
  const auto distance = pos - m_press;
  if (!m_moved && distance.manhattanLength() < 2.)
    return;
  m_moved = true;
  const QPoint delta = (distance / m_initialView.scale).toPoint();
  const auto original = m_start.tiles.at(m_drag).box;
  const int threshold = mods.testFlag(Qt::AltModifier) ? 0 : qRound(9 / m_initialView.scale);
  if (m_boundary) {
    shiftBoundary(delta, threshold);
    notify();
    return;
  }
  auto adjust = [&](int start, int length, int shift, bool horizontal, bool near) {
    int a = start, b = start + length;
    const bool resize = m_handle >= 0;
    const int minimum = std::min(180, length);
    if (!resize) {
      a += shift;
      b += shift;
    } else if (near) {
      a = std::clamp(a + shift, b - 32768, b - minimum);
    } else {
      b = std::clamp(b + shift, a + minimum, a + 32768);
    }
    int best = threshold + 1, correction = 0;
    auto trySnap = [&](int value) {
      if (std::abs(value) < best) {
        best = std::abs(value);
        correction = value;
      }
    };
    for (int i = 0; i < m_start.tiles.size(); ++i) {
      if (i == m_drag)
        continue;
      const auto r = m_start.tiles.at(i).box;
      const int lo = horizontal ? r.left() : r.top();
      const int hi = lo + (horizontal ? r.width() : r.height());
      for (const int v : {lo, hi, (lo + hi) / 2}) {
        if (!resize || near)
          trySnap(v - a);
        if (!resize || !near)
          trySnap(v - b);
      }
      if (!resize)
        trySnap((lo + hi - a - b) / 2);
    }
    if (!resize || near)
      a += correction;
    if (!resize || !near)
      b += correction;
    if (resize && near)
      a = std::clamp(a, b - 32768, b - minimum);
    if (resize && !near)
      b = std::clamp(b, a + minimum, a + 32768);
    return std::pair{a, b - a};
  };
  auto [x, w] = adjust(original.x(), original.width(), delta.x(), true, m_handle == 0 || m_handle == 2);
  auto [y, h] = adjust(original.y(), original.height(), delta.y(), false, m_handle < 2);
  m_layout.tiles[m_drag].box = QRect(x, y, w, h);
  notify();
}

void DisplayCanvas::mouseReleaseEvent(QMouseEvent *e)
{
  if (e->button() == Qt::LeftButton && dragging()) {
    drag(e->position(), e->modifiers());
    finish(false);
  }
}

void DisplayCanvas::finish(bool cancel)
{
  if (!dragging())
    return;
  if (cancel)
    m_layout = m_start;
  else
    remember(m_start);
  m_boundary.reset();
  m_hover = m_drag = m_handle = -1;
  setCursor(Qt::ArrowCursor);
  notify();
}

void DisplayCanvas::remember(const Layout &before)
{
  if (m_layout != before) {
    if (m_undo.size() >= 100)
      m_undo.removeFirst();
    m_undo.append(before);
    m_redo.clear();
  }
}

void DisplayCanvas::undo()
{
  if (dragging() || !canUndo())
    return;
  m_redo.append(m_layout);
  m_layout = m_undo.takeLast();
  notify();
}

void DisplayCanvas::redo()
{
  if (dragging() || !canRedo())
    return;
  m_undo.append(m_layout);
  m_layout = m_redo.takeLast();
  notify();
}

void DisplayCanvas::reset()
{
  if (dragging())
    return;
  auto before = m_layout;
  m_layout = m_initial;
  remember(before);
  notify();
}

void DisplayCanvas::lineUp(bool vertical)
{
  if (dragging())
    return;
  auto before = m_layout;
  QPoint start;
  for (auto &t : m_layout.tiles) {
    t.box.moveTopLeft(start);
    start += vertical ? QPoint(0, t.box.height()) : QPoint(t.box.width(), 0);
  }
  remember(before);
  notify();
}

void DisplayCanvas::leaveEvent(QEvent *)
{
  m_hover = -1;
  update();
}

bool DisplayCanvas::focusNextPrevChild(bool next)
{
  if (!m_editor || m_layout.tiles.empty() || dragging())
    return QWidget::focusNextPrevChild(next);
  const int index = m_selected + (next ? 1 : -1);
  if (index < 0 || index >= m_layout.tiles.size())
    return QWidget::focusNextPrevChild(next);
  m_selected = index;
  notify();
  return true;
}

void DisplayCanvas::keyPressEvent(QKeyEvent *e)
{
  if (dragging()) {
    if (e->key() == Qt::Key_Escape)
      finish(true);
    return;
  }
  if (e->matches(QKeySequence::Undo))
    return undo();
  if (e->matches(QKeySequence::Redo))
    return redo();
  if (m_selected >= 0 && e->key() >= Qt::Key_Left && e->key() <= Qt::Key_Down) {
    const auto before = m_layout;
    const int step = e->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1;
    const int x = int(e->key() == Qt::Key_Right) - int(e->key() == Qt::Key_Left);
    const int y = int(e->key() == Qt::Key_Down) - int(e->key() == Qt::Key_Up);
    m_layout.tiles[m_selected].box.translate(step * x, step * y);
    remember(before);
    notify();
    return;
  }
  QWidget::keyPressEvent(e);
}

void DisplayCanvas::notify()
{
  update();
  if (changed)
    changed();
}
