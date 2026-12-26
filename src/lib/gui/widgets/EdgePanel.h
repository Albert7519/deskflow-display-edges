// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#pragma once
#include <QWidget>
#include <functional>

class EdgeDiagram;
class QComboBox;
class QPushButton;
class QLabel;

class EdgePanel final : public QWidget
{
public:
  explicit EdgePanel(QWidget *parent, std::function<void()> restart);
  void refresh();
  void setClients(const QStringList &clients);

private:
  void adjustSeam();
  QString peerName() const;
  QComboBox *m_mode;
  QPushButton *m_adjust;
  QLabel *m_hint;
  EdgeDiagram *m_map;
  QStringList m_clients;
};
