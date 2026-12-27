/*
 * Deskflow -- mouse and keyboard sharing utility
 * SPDX-FileCopyrightText: (C) 2026 Deskflow Developers
 * SPDX-License-Identifier: GPL-2.0-only WITH LicenseRef-OpenSSL-Exception
 */

#include "ComputerLayoutView.h"

#include "ComputerSetupModel.h"
#include "LayoutGeometry.h"
#include "Theme.h"
#include "dialogs/ComputerSettingsDialog.h"

#include <QContextMenuEvent>
#include <QFontMetrics>
#include <QGraphicsItem>
#include <QGraphicsSceneMouseEvent>
#include <QKeyEvent>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QStyleOptionGraphicsItem>

#include <algorithm>

namespace {

// how close, in screen pixels, an edge has to be dragged to another before it snaps
constexpr qreal kSnapDistance = 12;

// empty space kept around the computers when fitting them in the view, as a fraction of their extent
constexpr qreal kFitMargin = 0.08;

// big enough that dragging never runs into the edge of the scene
const QRectF kSceneBounds(-1e6, -1e6, 2e6, 2e6);

} // namespace

//! One computer on the canvas, drawn as its monitors
class ComputerLayoutItem : public QGraphicsItem
{
public:
  ComputerLayoutItem(ComputerLayoutView *view, qsizetype index) : m_view(view), m_index(index)
  {
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    setCursor(Qt::OpenHandCursor);
    setPos(computer().layoutRect().topLeft());
    setToolTip(computer().name());
  }

  qsizetype index() const
  {
    return m_index;
  }

  QRectF boundingRect() const override
  {
    return QRectF(QPointF(0, 0), QSizeF(computer().layoutRect().size()));
  }

  void paint(QPainter *painter, const QStyleOptionGraphicsItem *, QWidget *) override
  {
    using State = ComputerLayoutView::State;
    painter->setRenderHint(QPainter::Antialiasing);

    // everything below is sized in screen pixels, so convert once
    const auto scale = painter->transform().m11() > 0 ? painter->transform().m11() : 1;
    const auto pixel = 1 / scale;

    const auto &colors = deskflow::gui::theme::colors();
    const bool current = m_view->currentComputer() == &computer();
    const bool missing = m_overlapping || m_view->stateOf(computer()) == State::Missing;
    const auto monitors = computer().monitors();
    // one just removed can be painted once more before the canvas is rebuilt
    if (computer().isNull() || monitors.isEmpty())
      return;

    QPen outline(missing ? colors.bad : current ? colors.accent : colors.screenBorder, current ? 2.5 : 1.5);
    if (missing)
      outline.setStyle(Qt::DashLine);
    outline.setCosmetic(true);
    painter->setPen(outline);
    painter->setBrush(missing ? colors.badBackground : current ? colors.accentBackground : colors.screen);

    // a small gap keeps the outlines of neighbours apart however far the view is zoomed out
    const auto inset = 3 * pixel;
    for (const auto &monitor : monitors)
      painter->drawRoundedRect(QRectF(monitor).adjusted(inset, inset, -inset, -inset), 4 * pixel, 4 * pixel);

    // labels are drawn in screen pixels so they stay readable at any zoom
    const auto toDevice = painter->transform();
    painter->save();
    painter->resetTransform();

    if (monitors.size() > 1) {
      auto numberFont = m_view->font();
      numberFont.setPointSizeF(numberFont.pointSizeF() * 0.85);
      painter->setFont(numberFont);
      painter->setPen(colors.soft);
      for (qsizetype i = 0; i < monitors.size(); ++i) {
        const auto corner = toDevice.mapRect(QRectF(monitors.at(i))).adjusted(10, 7, 0, 0);
        painter->drawText(corner, Qt::AlignLeft | Qt::AlignTop, QString::number(i + 1));
      }
    }

    // on the biggest monitor rather than the middle of the group, which may be a gap between monitors
    const auto largest = std::ranges::max_element(monitors, {}, [](const QRect &monitor) {
      return static_cast<qint64>(monitor.width()) * monitor.height();
    });
    paintName(painter, toDevice.mapRect(QRectF(*largest)));
    painter->restore();
  }

  //! The computer's monitors where they are on the canvas
  QList<QRectF> sceneMonitors() const
  {
    QList<QRectF> rects;
    for (const auto &monitor : computer().monitors())
      rects.append(mapRectToScene(QRectF(monitor)));
    return rects;
  }

protected:
  QVariant itemChange(GraphicsItemChange change, const QVariant &value) override
  {
    if (change == ItemPositionChange && m_snapping) {
      const auto snapped = m_view->snap(m_index, value.toPointF());
      const bool overlapping = m_view->overlapsOthers(m_index, QRectF(snapped, boundingRect().size()));
      if (overlapping != m_overlapping) {
        m_overlapping = overlapping;
        update();
      }
      return snapped;
    }
    return QGraphicsItem::itemChange(change, value);
  }

  void mousePressEvent(QGraphicsSceneMouseEvent *event) override
  {
    m_start = pos();
    m_snapping = true;
    setCursor(Qt::ClosedHandCursor);
    QGraphicsItem::mousePressEvent(event);
  }

  void mouseReleaseEvent(QGraphicsSceneMouseEvent *event) override
  {
    QGraphicsItem::mouseReleaseEvent(event);
    setCursor(Qt::OpenHandCursor);
    if (m_snapping) {
      m_snapping = false;
      m_overlapping = false;
      m_view->finishMove(this, m_start);
    }
  }

  void mouseDoubleClickEvent(QGraphicsSceneMouseEvent *) override
  {
    m_view->editComputer(m_index);
  }

private:
  Computer &computer() const
  {
    return m_view->computerAt(m_index);
  }

  QString note() const
  {
    using State = ComputerLayoutView::State;
    if (computer().isServer())
      return ComputerLayoutView::tr("This computer");
    switch (m_view->stateOf(computer())) {
    case State::Connected:
      return ComputerLayoutView::tr("Connected");
    case State::Waiting:
      return ComputerLayoutView::tr("Waiting...");
    case State::Missing:
      return ComputerLayoutView::tr("Unreachable");
    case State::Idle:
      break;
    }
    return {};
  }

  //! The computer's name centred on its biggest monitor, and what it's doing under it
  void paintName(QPainter *painter, const QRectF &area) const
  {
    using State = ComputerLayoutView::State;
    auto nameFont = m_view->font();
    nameFont.setWeight(QFont::DemiBold);
    nameFont.setPointSizeF(nameFont.pointSizeF() * 1.1);
    auto noteFont = m_view->font();
    noteFont.setPointSizeF(noteFont.pointSizeF() * 0.9);

    const QFontMetrics nameMetrics(nameFont);
    const QFontMetrics noteMetrics(noteFont);
    const auto maxWidth = static_cast<int>(area.width()) - 16;
    const auto name = nameMetrics.elidedText(computer().name(), Qt::ElideRight, maxWidth);
    const auto status = noteMetrics.elidedText(note(), Qt::ElideRight, maxWidth);
    const auto height = nameMetrics.height() + (status.isEmpty() ? 0 : noteMetrics.height());

    const auto &colors = deskflow::gui::theme::colors();
    const auto state = m_view->stateOf(computer());
    painter->setPen(colors.ink);
    painter->setFont(nameFont);
    const QRectF nameRect(area.left(), area.center().y() - height / 2.0, area.width(), nameMetrics.height());
    painter->drawText(nameRect, Qt::AlignCenter, name);
    if (!status.isEmpty()) {
      painter->setPen(state == State::Connected ? colors.good : state == State::Missing ? colors.bad : colors.soft);
      painter->setFont(noteFont);
      const QRectF statusRect(nameRect.left(), nameRect.bottom(), nameRect.width(), noteMetrics.height());
      painter->drawText(statusRect, Qt::AlignCenter, status);
    }
  }

  ComputerLayoutView *m_view;
  qsizetype m_index;
  QPointF m_start;
  bool m_snapping = false;
  bool m_overlapping = false;
};

ComputerLayoutView::ComputerLayoutView(QWidget *parent) : QGraphicsView(parent)
{
  setScene(&m_scene);
  setSceneRect(kSceneBounds);
  setRenderHint(QPainter::Antialiasing);
  setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
  setTransformationAnchor(QGraphicsView::AnchorViewCenter);
  setViewportUpdateMode(QGraphicsView::FullViewportUpdate);
  setFocusPolicy(Qt::StrongFocus);
  setFrameShape(QFrame::NoFrame);

  connect(&m_scene, &QGraphicsScene::selectionChanged, this, [this] {
    // clicking beside the computers selects none, which leaves the last one current
    if (const auto *item = selectedItem())
      setCurrentComputer(computerAt(item->index()).name());
  });
}

ComputerLayoutView::~ComputerLayoutView()
{
  // the scene goes after this, and would say its selection changed
  m_scene.disconnect(this);
}

void ComputerLayoutView::setModel(ComputerSetupModel *model)
{
  m_model = model;
  reload();
}

void ComputerLayoutView::reload()
{
  m_scene.clear();
  if (m_model == nullptr)
    return;

  auto &computers = m_model->m_computers;
  for (qsizetype i = 0; i < computers.size(); ++i) {
    auto &computer = computers[i];
    if (computer.isNull())
      continue;
    computers.placeInLayout(computer);
    m_scene.addItem(new ComputerLayoutItem(this, i));
  }
  fitToComputers();
  Q_EMIT currentChanged();
}

void ComputerLayoutView::setStates(const QMap<QString, State> &states)
{
  if (m_states == states)
    return;
  m_states = states;
  viewport()->update();
}

ComputerLayoutView::State ComputerLayoutView::stateOf(const Computer &computer) const
{
  return m_states.value(computer.name(), State::Idle);
}

Computer *ComputerLayoutView::currentComputer() const
{
  if (m_model == nullptr)
    return nullptr;

  Computer *server = nullptr;
  for (auto &computer : m_model->m_computers) {
    if (computer.isNull())
      continue;
    if (computer.name() == m_currentName)
      return &computer;
    if (computer.isServer())
      server = &computer;
  }
  return server;
}

void ComputerLayoutView::setCurrentComputer(const QString &name)
{
  if (m_currentName == name)
    return;
  m_currentName = name;
  viewport()->update();
  Q_EMIT currentChanged();
}

void ComputerLayoutView::addComputer()
{
  if (m_model == nullptr || m_model->isFull())
    return;

  Computer computer;
  if (ComputerSettingsDialog dialog(this, &computer, &m_model->m_computers); dialog.exec() != QDialog::Accepted)
    return;

  m_model->m_computers.placeInLayout(computer);
  m_model->m_computers.addComputerToFirstEmpty(computer);
  m_currentName = computer.name();
  reload();
  Q_EMIT computersEdited();
}

void ComputerLayoutView::editCurrentComputer()
{
  if (const auto *current = currentComputer())
    editComputer(current - m_model->m_computers.constData());
}

void ComputerLayoutView::removeCurrentComputer()
{
  if (const auto *current = currentComputer())
    removeComputer(current - m_model->m_computers.constData());
}

void ComputerLayoutView::resizeEvent(QResizeEvent *event)
{
  QGraphicsView::resizeEvent(event);
  fitToComputers();
}

void ComputerLayoutView::keyPressEvent(QKeyEvent *event)
{
  if (const auto *item = selectedItem();
      item && (event->key() == Qt::Key_Delete || event->key() == Qt::Key_Backspace)) {
    removeComputer(item->index());
    return;
  }
  QGraphicsView::keyPressEvent(event);
}

void ComputerLayoutView::contextMenuEvent(QContextMenuEvent *event)
{
  auto *item = dynamic_cast<ComputerLayoutItem *>(itemAt(event->pos()));
  if (item == nullptr) {
    QGraphicsView::contextMenuEvent(event);
    return;
  }

  const auto index = item->index();
  QMenu menu(this);
  menu.addAction(tr("Edit…"), this, [this, index] { editComputer(index); });
  auto *remove = menu.addAction(tr("Remove"), this, [this, index] { removeComputer(index); });
  remove->setEnabled(!computerAt(index).isServer());
  menu.exec(event->globalPos());
}

void ComputerLayoutView::drawForeground(QPainter *painter, const QRectF &)
{
  // mark where the cursor crosses, from where the items are now so a drag shows it live. the server only crosses
  // where there's a monitor on both sides, so a gap beside a shorter monitor isn't marked
  QList<QList<QRectF>> computers;
  for (const auto *item : m_scene.items()) {
    if (const auto *computer = dynamic_cast<const ComputerLayoutItem *>(item))
      computers.append(computer->sceneMonitors());
  }

  const auto edges = deskflow::gui::layout::sharedEdges(computers);

  QPen line(deskflow::gui::theme::colors().good, 4, Qt::SolidLine, Qt::RoundCap);
  line.setCosmetic(true);
  painter->setPen(line);
  for (const auto &edge : edges)
    painter->drawLine(edge);
}

void ComputerLayoutView::drawBackground(QPainter *painter, const QRectF &rect)
{
  painter->fillRect(rect, deskflow::gui::theme::colors().background);
  if (!m_scene.items().isEmpty())
    return;

  painter->save();
  painter->resetTransform();
  painter->setPen(palette().color(QPalette::PlaceholderText));
  painter->drawText(viewport()->rect(), Qt::AlignCenter, tr("No computers yet"));
  painter->restore();
}

QSize ComputerLayoutView::sizeHint() const
{
  // QGraphicsView sizes itself from the scene, which is deliberately huge, so ask for something sensible
  return {640, 360};
}

Computer &ComputerLayoutView::computerAt(qsizetype index) const
{
  return m_model->m_computers[index];
}

QList<QRectF> ComputerLayoutView::otherRects(qsizetype index) const
{
  QList<QRectF> rects;
  const auto &computers = m_model->m_computers;
  for (qsizetype i = 0; i < computers.size(); ++i) {
    if (i != index && !computers.at(i).isNull() && computers.at(i).hasLayout())
      rects.append(QRectF(computers.at(i).layoutRect()));
  }
  return rects;
}

QPointF ComputerLayoutView::snap(qsizetype index, const QPointF &proposed) const
{
  const auto size =
      index < 0 ? QSizeF(deskflow::gui::layout::kDefaultComputerSize) : QSizeF(computerAt(index).layoutRect().size());
  const auto scale = transform().m11() > 0 ? transform().m11() : 1;
  const auto snapped =
      deskflow::gui::layout::snapPosition(QRectF(proposed, size), otherRects(index), kSnapDistance / scale);

  // layout positions are whole pixels
  return QPointF(qRound(snapped.x()), qRound(snapped.y()));
}

bool ComputerLayoutView::overlapsOthers(qsizetype index, const QRectF &rect) const
{
  return deskflow::gui::layout::overlapsAny(rect, otherRects(index));
}

void ComputerLayoutView::finishMove(ComputerLayoutItem *item, const QPointF &start)
{
  const auto index = item->index();
  const QRectF moved(item->pos(), item->boundingRect().size());
  if (overlapsOthers(index, moved)) {
    // computers can't share space, put it back where it came from
    item->setPos(start);
    item->update();
    return;
  }

  if (item->pos() == start)
    return;

  computerAt(index).moveLayoutTo(item->pos().toPoint());
  fitToComputers();
  Q_EMIT computerMoved();
}

void ComputerLayoutView::editComputer(qsizetype index)
{
  ComputerSettingsDialog dialog(this, &computerAt(index), &m_model->m_computers);
  if (dialog.exec() != QDialog::Accepted)
    return;
  m_currentName = computerAt(index).name();

  // the item that asked may still be handling the click, so rebuild once it's done
  QMetaObject::invokeMethod(this, &ComputerLayoutView::reload, Qt::QueuedConnection);
  Q_EMIT computersEdited();
}

void ComputerLayoutView::removeComputer(qsizetype index)
{
  // the server is this computer, it can't be left out
  if (computerAt(index).isServer())
    return;

  const auto name = computerAt(index).name();
  if (QMessageBox::question(
          this, tr("Remove a computer"), tr("Remove %1 from the layout? Its settings are forgotten too.").arg(name)
      ) != QMessageBox::Yes)
    return;

  computerAt(index) = Computer();
  m_currentName.clear();
  QMetaObject::invokeMethod(this, &ComputerLayoutView::reload, Qt::QueuedConnection);
  Q_EMIT computersEdited();
}

void ComputerLayoutView::fitToComputers()
{
  const auto bounds = m_scene.itemsBoundingRect();
  if (bounds.isEmpty()) {
    resetTransform();
    return;
  }

  const auto margin = std::max(bounds.width(), bounds.height()) * kFitMargin;
  fitInView(bounds.adjusted(-margin, -margin, margin, margin), Qt::KeepAspectRatio);
}

ComputerLayoutItem *ComputerLayoutView::selectedItem() const
{
  const auto selected = m_scene.selectedItems();
  return selected.isEmpty() ? nullptr : dynamic_cast<ComputerLayoutItem *>(selected.first());
}
