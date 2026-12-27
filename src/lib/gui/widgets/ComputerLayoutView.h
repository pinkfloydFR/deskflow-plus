/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#pragma once

#include <QGraphicsScene>
#include <QGraphicsView>
#include <QMap>

class Computer;
class ComputerLayoutItem;
class ComputerSetupModel;

//! Free-form computer layout: drag computers anywhere and they snap to each other
/*!
Each computer is drawn as its monitors, at their real proportions, and can be
moved anywhere it doesn't overlap another computer. Computers whose edges touch
are neighbours, and the cursor crosses wherever they touch. Double click a
computer to edit it, or press Delete to remove it. One computer is always the
current one, whose details are shown next to the canvas.
*/
class ComputerLayoutView : public QGraphicsView
{
  Q_OBJECT
  friend class ComputerLayoutItem;

public:
  //! How a computer is doing, which decides how it's drawn
  enum class State
  {
    Idle, //!< nothing is shared, so there's nothing to say
    Connected,
    Waiting,
    Missing
  };

  explicit ComputerLayoutView(QWidget *parent = nullptr);
  ~ComputerLayoutView() override;

  void setModel(ComputerSetupModel *model);

  //! Rebuild the canvas from the model's computers
  void reload();

  //! The state of each computer but this one, by name. Those left out are idle
  void setStates(const QMap<QString, State> &states);
  State stateOf(const Computer &computer) const;

  //! The computer whose details to show, this one unless another was picked, or null when there are none
  Computer *currentComputer() const;
  void setCurrentComputer(const QString &name);

  void addComputer();
  void editCurrentComputer();
  void removeCurrentComputer();

  QSize sizeHint() const override;

Q_SIGNALS:
  void currentChanged();
  //! A computer was dragged to another place
  void computerMoved();
  //! A computer was added, changed or removed
  void computersEdited();

protected:
  void resizeEvent(QResizeEvent *event) override;
  void keyPressEvent(QKeyEvent *event) override;
  void contextMenuEvent(QContextMenuEvent *event) override;
  void drawBackground(QPainter *painter, const QRectF &rect) override;
  void drawForeground(QPainter *painter, const QRectF &rect) override;

private:
  Computer &computerAt(qsizetype index) const;
  QList<QRectF> otherRects(qsizetype index) const;
  QPointF snap(qsizetype index, const QPointF &proposed) const;
  bool overlapsOthers(qsizetype index, const QRectF &rect) const;
  void finishMove(ComputerLayoutItem *item, const QPointF &start);
  void editComputer(qsizetype index);
  void removeComputer(qsizetype index);
  void fitToComputers();
  ComputerLayoutItem *selectedItem() const;

  ComputerSetupModel *m_model = nullptr;
  QMap<QString, State> m_states;
  QString m_currentName;
  QGraphicsScene m_scene;
};
