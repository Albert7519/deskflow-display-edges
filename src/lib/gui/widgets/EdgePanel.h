// Created for Deskflow Edges by Albert7519 on 2026-12-27.
// SPDX-FileCopyrightText: 2026 Albert7519
// SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
#pragma once
#include <QWidget>
#include <functional>

class DisplayCanvas;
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
  void adjustLayout(bool useSaved = false);
  QStringList peers() const;
  QComboBox *m_mode;
  QPushButton *m_adjust;
  QLabel *m_hint;
  DisplayCanvas *m_map;
  std::function<void()> m_restart;
  QStringList m_clients;
};
