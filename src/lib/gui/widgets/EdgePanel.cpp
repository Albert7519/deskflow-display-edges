// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#include "EdgePanel.h"
#include "common/DisplayEdges.h"
#include "common/I18N.h"
#include "common/Settings.h"

#include <CoreGraphics/CoreGraphics.h>
#include <QApplication>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QScreen>
#include <QSlider>
#include <QTimer>
#include <QVBoxLayout>
#include <cmath>

using namespace deskflow::server;

namespace {
QString label(const char *en, const char *zh)
{
  return QString::fromUtf8(I18N::currentLanguage().startsWith("zh") ? zh : en);
}

QRectF rect(const Display &d)
{
  return {double(d.x.begin), double(d.y.begin), double(d.x.end - d.x.begin), double(d.y.end - d.y.begin)};
}

QString displayName(const Display &d)
{
  for (const auto *screen : QGuiApplication::screens()) {
    if (screen->geometry().topLeft() == rect(d).topLeft())
      return screen->name();
  }
  return label("Mac display", "Mac 屏幕");
}

struct Seam
{
  CGDirectDisplayID id;
  int x;
  int y;
  int height;
  int laptopHeight;
  int index;
  CGDirectDisplayID mainId;
  int width;

  bool matches(const std::optional<Seam> &now, int expectedY) const;
};

bool Seam::matches(const std::optional<Seam> &now, int expectedY) const
{
  return now && now->id == id && now->mainId == mainId && now->x == x && now->y == expectedY &&
         now->height == height && now->laptopHeight == laptopHeight && now->width == width;
}

// The adjustable seam is intentionally limited to side-by-side displays.
// More complex topologies remain under the macOS display settings.
std::optional<Seam> seam(const DisplayEdges &geometry, const QString &corner)
{
  if (geometry.displays.size() != 2 || corner.isEmpty())
    return {};
  CGDirectDisplayID ids[2]{};
  uint32_t count = 0;
  if (CGGetActiveDisplayList(2, ids, &count) != kCGErrorSuccess || count != 2)
    return {};
  auto main = CGMainDisplayID();
  auto other = ids[0] == main ? ids[1] : ids[0];
  const CGRect a = CGDisplayBounds(main);
  const CGRect b = CGDisplayBounds(other);
  if ((corner.endsWith("E") ? CGRectGetMaxX(a) != b.origin.x : CGRectGetMaxX(b) != a.origin.x) ||
      a.origin.y != 0 || CGDisplayIsInMirrorSet(other))
    return {};
  for (int i = 0; i < 2; ++i) {
    if (geometry.displays[i].x.begin == b.origin.x && geometry.displays[i].y.begin == b.origin.y)
      return Seam{other, int(b.origin.x), int(b.origin.y), int(a.size.height), int(b.size.height), i,
                  main, int(b.size.width)};
  }
  return {};
}

bool moveDisplay(const Seam &s, int y, CGConfigureOption scope)
{
  CGDisplayConfigRef changes = nullptr;
  if (CGBeginDisplayConfiguration(&changes) != kCGErrorSuccess)
    return false;
  if (CGConfigureDisplayOrigin(changes, s.id, s.x, y) != kCGErrorSuccess) {
    CGCancelDisplayConfiguration(changes);
    return false;
  }
  return CGCompleteDisplayConfiguration(changes, scope) == kCGErrorSuccess;
}
} // namespace

class EdgeDiagram final : public QWidget
{
public:
  explicit EdgeDiagram(QWidget *parent) : QWidget(parent)
  {
    setFixedHeight(182);
    setMinimumWidth(420);
    setAccessibleName(label("Display arrangement", "屏幕排列"));
  }

  void setMap(const DisplayEdges &geometry, const QString &corner, const QString &peer, bool online)
  {
    m_geometry = geometry;
    m_plan = geometry.plan(corner.toStdString());
    m_peer = peer;
    m_online = online;
    update();
  }

protected:
  void paintEvent(QPaintEvent *) override
  {
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const bool dark = palette().window().color().lightness() < 128;
    const QColor ink(dark ? "#edf4ff" : "#142d45");
    const QColor dim(dark ? "#b4c6d9" : "#415a72");
    const QColor accent(dark ? "#54e4c0" : "#06795b");
    const QColor base(dark ? "#19222c" : "#eef3f8");
    p.setPen(Qt::NoPen);
    p.setBrush(base);
    p.drawRoundedRect(rect(), 11, 11);
    if (m_geometry.displays.empty())
      return;
    QRectF world;
    for (const auto &d : m_geometry.displays)
      world |= ::rect(d);
    if (m_plan)
      world |= ::rect(m_plan->peer);
    const qreal scale = std::min((width() - 28) / world.width(), (height() - 22) / world.height());
    const auto point = [&](QPointF pos) { return (pos - world.center()) * scale + QRectF(rect()).center(); };
    const auto draw = [&](const Display &display, QString name, QString info, bool remote) {
      const auto r = ::rect(display);
      const auto card = QRectF(point(r.topLeft()), point(r.bottomRight())).adjusted(3, 3, -3, -3);
      if (card.width() < 5 || card.height() < 5)
        return;
      p.save();
      p.setPen(QPen(remote ? accent : QColor(dark ? "#52799e" : "#9fb9cf"), 1.25,
                    remote && !m_online ? Qt::DashLine : Qt::SolidLine));
      p.setBrush(remote ? QColor(dark ? "#133e39" : "#ceefe5") : QColor(dark ? "#25384c" : "#ffffff"));
      p.drawRoundedRect(card, 7, 7);
      p.setClipRect(card);
      auto f = font();
      f.setPixelSize(card.height() < 28 ? 11 : 13);
      f.setWeight(QFont::DemiBold);
      p.setFont(f);
      p.setPen(remote ? accent : ink);
      const bool details = card.height() >= 49;
      p.drawText(card.translated(0, details ? -9 : 0), Qt::AlignCenter,
                 p.fontMetrics().elidedText(name, Qt::ElideMiddle, qMax(1, int(card.width()) - 10)));
      if (details) {
        f.setWeight(QFont::Normal);
        f.setPixelSize(11);
        p.setFont(f);
        p.setPen(dim);
        p.drawText(card.translated(0, 10), Qt::AlignCenter,
                   p.fontMetrics().elidedText(info, Qt::ElideRight, qMax(1, int(card.width()) - 10)));
      }
      p.restore();
    };
    for (const auto &d : m_geometry.displays) {
      const auto r = ::rect(d);
      auto name = displayName(d);
      if (name.startsWith("Built-in") || name == label("Mac display", "Mac 屏幕"))
        name = label("Mac display", "Mac 内屏");
      draw(d, name, QStringLiteral("%1 × %2").arg(r.width()).arg(r.height()), false);
    }
    if (!m_plan)
      return;
    draw(m_plan->peer, m_peer, m_online ? label("Connected", "已连接") : label("Client", "客户端"), true);
    auto arrow = [&](QPointF center, int angle) {
      p.save();
      p.translate(point(center));
      p.rotate(angle);
      p.setBrush(accent);
      p.setPen(Qt::NoPen);
      p.drawEllipse(QPointF(), 9, 9);
      p.setPen(QPen(base, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
      p.drawLine(-5, 0, 5, 0);
      for (int side : {-1, 1}) {
        p.drawLine(5 * side, 0, 2 * side, 3);
        p.drawLine(5 * side, 0, 2 * side, -3);
      }
      p.restore();
    };
    const auto remote = ::rect(m_plan->peer);
    if (m_plan->horizontal)
      arrow({m_plan->right ? remote.left() : remote.right(), remote.center().y()}, 0);
    if (m_plan->vertical)
      arrow({remote.center().x(), m_plan->top ? remote.bottom() : remote.top()}, 90);
  }

private:
  DisplayEdges m_geometry;
  std::optional<CornerPlan> m_plan;
  QString m_peer;
  bool m_online = false;
};

EdgePanel::EdgePanel(QWidget *parent, std::function<void()> restart) : QWidget(parent)
{
  auto layout = new QVBoxLayout(this);
  layout->setContentsMargins(4, 6, 4, 5);
  layout->setSpacing(7);
  auto toolbar = new QHBoxLayout();
  auto title = new QLabel(label("Client position", "客户端位置"), this);
  auto f = font();
  f.setWeight(QFont::DemiBold);
  title->setFont(f);
  toolbar->addWidget(title);
  m_mode = new QComboBox(this);
  title->setBuddy(m_mode);
  m_mode->addItem(label("Standard grid", "标准网格"), QString());
  m_mode->addItem(label("Top right", "右上方"), "NE");
  m_mode->addItem(label("Top left", "左上方"), "NW");
  m_mode->addItem(label("Bottom right", "右下方"), "SE");
  m_mode->addItem(label("Bottom left", "左下方"), "SW");
  m_mode->setCurrentIndex(qMax(0, m_mode->findData(Settings::value(Settings::Server::DisplayCorner))));
  toolbar->addWidget(m_mode);
  toolbar->addStretch();
  m_adjust = new QPushButton(label("Adjust split…", "调整分界…"), this);
  toolbar->addWidget(m_adjust);
  layout->addLayout(toolbar);
  m_map = new EdgeDiagram(this);
  layout->addWidget(m_map);
  m_hint = new QLabel(this);
  m_hint->setTextFormat(Qt::PlainText);
  m_hint->setWordWrap(true);
  m_hint->setMinimumHeight(34);
  layout->addWidget(m_hint);
  connect(m_adjust, &QPushButton::clicked, this, &EdgePanel::adjustSeam);
  connect(m_mode, &QComboBox::activated, this, [this, restart](int) {
    if (Settings::value(Settings::Server::DisplayCorner).toString() == m_mode->currentData().toString())
      return;
    Settings::setValue(Settings::Server::DisplayCorner, m_mode->currentData());
    refresh();
    restart();
  });
  auto debounce = new QTimer(this);
  debounce->setSingleShot(true);
  debounce->setInterval(250);
  connect(debounce, &QTimer::timeout, this, &EdgePanel::refresh);
  const auto watch = [debounce](QScreen *screen) {
    connect(screen, &QScreen::geometryChanged, debounce, [debounce] { debounce->start(); });
    debounce->start();
  };
  for (auto *screen : QGuiApplication::screens())
    watch(screen);
  connect(qApp, &QGuiApplication::screenAdded, this, watch);
  connect(qApp, &QGuiApplication::screenRemoved, this, [debounce] { debounce->start(); });
  refresh();
}

QString EdgePanel::peerName() const
{
  auto names = Settings::knownComputers();
  names.removeAll(Settings::value(Settings::Core::ComputerName).toString());
  return names.size() == 1 ? names.front() : QString{};
}

void EdgePanel::setClients(const QStringList &clients)
{
  m_clients = clients;
  refresh();
}

void EdgePanel::refresh()
{
  const auto peer = peerName();
  const auto corner = peer.isEmpty() ? QString() : m_mode->currentData().toString();
  const auto geometry = primaryDisplayEdges();
  const auto plan = geometry.plan(corner.toStdString());
  m_mode->setEnabled(!peer.isEmpty());
  m_adjust->setEnabled(seam(geometry, corner).has_value());
  m_map->setMap(geometry, corner, peer, m_clients.contains(peer));
  if (peer.isEmpty()) {
    m_hint->setText(label("Pair one client to use automatic corners.", "配对一台客户端后，可开启自动跨屏布局。"));
  } else if (plan && plan->horizontal && plan->vertical) {
    const auto source = std::find_if(geometry.displays.begin(), geometry.displays.end(), [&](const Display &d) {
      const bool touches = plan->right ? d.x.end == plan->peer.x.begin : d.x.begin == plan->peer.x.end;
      return touches && d.y.begin <= plan->peer.y.begin && d.y.end >= plan->peer.y.end;
    });
    const auto height = source == geometry.displays.end() ? 0 : source->y.end - source->y.begin;
    const int share = plan->sidePercent(height);
    const auto side = plan->right ? label("right", "右") : label("left", "左");
    const auto end = plan->top ? label("top", "上") : label("bottom", "下");
    const auto screen = source == geometry.displays.end() ? label("Mac display", "本机屏幕") : displayName(*source);
    m_hint->setText(label("%1 · %2 edge, %3 %4%   /   Other display · %3 edge",
                          "%1 %2侧的%3方 %4%  ·  另一块屏幕的%3边缘").arg(screen, side, end).arg(share));
  } else if (plan) {
    const auto side = plan->vertical ? (plan->top ? label("top", "上") : label("bottom", "下"))
                                     : (plan->right ? label("right", "右") : label("left", "左"));
    m_hint->setText(label("Single path via the %1 edge. Two paths resume when the corner is open.",
                          "当前从%1边缘切换。屏幕排列留出空角后，自动恢复双向入口。").arg(side));
  } else {
    m_hint->setText(label("Using the regular server layout. Choose a corner above for automatic routing.",
                          "正在使用服务器原有布局。选择客户端所在的角落即可自动匹配屏幕边缘。"));
  }
}

void EdgePanel::adjustSeam()
{
  const auto corner = m_mode->currentData().toString();
  auto geometry = primaryDisplayEdges();
  const auto saved = seam(geometry, corner);
  if (!saved)
    return;
  const auto original = *saved;
  const bool top = corner.startsWith("N");
  QDialog dialog(this);
  dialog.setWindowTitle(label("Adjust display split", "调整屏幕分界"));
  dialog.setMinimumWidth(480);
  auto layout = new QVBoxLayout(&dialog);
  auto diagram = new EdgeDiagram(&dialog);
  layout->addWidget(diagram);
  auto note = new QLabel(&dialog);
  layout->addWidget(note);
  auto row = new QHBoxLayout;
  auto slider = new QSlider(Qt::Horizontal, &dialog);
  slider->setAccessibleName(label("Client edge share", "客户端占主屏侧边比例"));
  slider->setRange(10, 90);
  const int distance = top ? original.y : original.height - original.y - original.laptopHeight;
  slider->setValue(qRound(100.0 * distance / original.height));
  row->addWidget(slider);
  auto split = new QPushButton(label("Equal split", "均分"), &dialog);
  split->setAutoDefault(false);
  connect(split, &QPushButton::clicked, slider, [slider] { slider->setValue(50); });
  row->addWidget(split);
  layout->addLayout(row);
  auto info = new QLabel(label("Applies to macOS Displays. The original position returns after 15 seconds unless kept.",
                               "将改变 macOS 的显示器排列。若未确认保留，15 秒后会恢复原位置。"), &dialog);
  info->setWordWrap(true);
  layout->addWidget(info);
  auto buttons = new QDialogButtonBox(QDialogButtonBox::Apply | QDialogButtonBox::Cancel, &dialog);
  layout->addWidget(buttons);
  connect(buttons->button(QDialogButtonBox::Apply), &QPushButton::clicked, &dialog, &QDialog::accept);
  connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
  const auto update = [&] {
    int edge = qRound(original.height * slider->value() / 100.0);
    int y = top ? edge : original.height - edge - original.laptopHeight;
    geometry.displays[original.index].y = {y, y + original.laptopHeight};
    const int local = std::min(100 - slider->value(), qRound(100.0 * original.laptopHeight / original.height));
    const int gap = 100 - slider->value() - local;
    auto text = label("Client   %1%     ·     Mac   %2%", "客户端占 %1%     ·     Mac 占 %2%")
                    .arg(slider->value()).arg(local);
    if (gap > 0)
      text += label("     ·     No display   %1%", "     ·     无屏幕相邻 %1%").arg(gap);
    note->setText(text);
    diagram->setMap(geometry, corner, peerName(), m_clients.contains(peerName()));
  };
  connect(slider, &QSlider::valueChanged, &dialog, update);
  update();
  if (dialog.exec() != QDialog::Accepted)
    return;
  const int y = geometry.displays[original.index].y.begin;
  if (y == original.y)
    return;
  auto failed = [&] {
    QMessageBox::warning(this, window()->windowTitle(),
                         label("Check the current arrangement in macOS Displays before retrying.",
                               "显示器排列已变化或调整失败。请在系统设置的「显示器」里核对后重试。"));
  };
  const auto current = seam(primaryDisplayEdges(), corner);
  if (!original.matches(current, original.y) || !moveDisplay(original, y, kCGConfigureForSession)) {
    failed();
    return;
  }
  QMessageBox confirm(QMessageBox::Question, dialog.windowTitle(),
                      label("Keep this arrangement?", "保留新的屏幕排列？"), QMessageBox::NoButton, this);
  // Native alerts take a snapshot of the message when opened. A Qt dialog
  // keeps the remaining-time label live as the revert timer counts down.
  confirm.setOption(QMessageBox::Option::DontUseNativeDialog, true);
  auto keep = confirm.addButton(label("Keep", "保留"), QMessageBox::AcceptRole);
  auto revert = confirm.addButton(label("Restore", "恢复原位"), QMessageBox::RejectRole);
  confirm.setDefaultButton(revert);
  QTimer timer;
  int remaining = 15;
  auto countdown = [&] {
    confirm.setInformativeText(label("Restoring in %1 seconds", "%1 秒后将自动恢复").arg(remaining));
    if (remaining-- <= 0)
      confirm.reject();
  };
  connect(&timer, &QTimer::timeout, &confirm, countdown);
  countdown();
  timer.start(1000);
  confirm.exec();
  timer.stop();
  // A hotplug or a concurrent change in System Settings supersedes our preview.
  if (!original.matches(seam(primaryDisplayEdges(), corner), y)) {
    failed();
  } else if (confirm.clickedButton() == keep) {
    if (!moveDisplay(original, y, kCGConfigurePermanently)) {
      moveDisplay(original, original.y, kCGConfigureForSession);
      failed();
    }
  } else if (!moveDisplay(original, original.y, kCGConfigureForSession)) {
    failed();
  }
  refresh();
}
