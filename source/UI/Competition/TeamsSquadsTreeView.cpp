#include "TeamsSquadsTreeView.h"
#include "ui_TeamsSquadsTreeView.h"

TeamsSquadsTreeView::TeamsSquadsTreeView(TeamsSquadsTreeModel *model, QWidget *parent) :
    QWidget(parent),
    ui(new Ui::TeamsSquadsTreeView),
    model(model)
{
    ui->setupUi(this);
    ui->treeView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    ui->treeView->setModel(model);

    removeAction = new QAction(this);
    removeAction->setShortcut(Qt::CTRL | Qt::Key_D);
    this->addAction(removeAction);
    connect(removeAction, &QAction::triggered, this, &TeamsSquadsTreeView::onRemoveActionTriggered);

    upAction = new QAction(this);
    upAction->setShortcut(Qt::CTRL | Qt::Key_Up);
    this->addAction(upAction);
    connect(upAction, &QAction::triggered, this, &TeamsSquadsTreeView::onUpActionTriggered);

    downAction = new QAction(this);
    downAction->setShortcut(Qt::CTRL | Qt::Key_Down);
    this->addAction(downAction);
    connect(downAction, &QAction::triggered, this, &TeamsSquadsTreeView::onDownActionTriggered);

    connect(ui->treeView, &QTreeView::doubleClicked, this, &TeamsSquadsTreeView::treeViewDoubleClicked);
}

TeamsSquadsTreeView::~TeamsSquadsTreeView()
{
    delete ui;
}

void TeamsSquadsTreeView::onRemoveActionTriggered()
{
    if(!isEnabled() || !model || !ui->treeView->selectionModel())return;
    const auto rows=ui->treeView->selectionModel()->selectedRows();
    if(rows.isEmpty() || rows.first().parent().isValid())return;
    const int row=rows.first().row();
    auto *teams=model->getTeams();
    if(!teams || row<0 || row>=teams->size())return;
    teams->removeAt(row);
    emit needToUpdateModel();

    if(model && model->rowCount()>0)
        ui->treeView->setCurrentIndex(model->index(qMin(row,model->rowCount()-1),0));
}

void TeamsSquadsTreeView::onUpActionTriggered()
{
    if(!isEnabled() || !model || !ui->treeView->selectionModel())return;
    const auto rows=ui->treeView->selectionModel()->selectedRows();
    if(rows.isEmpty() || rows.first().parent().isValid())return;
    model->moveTeam(rows.first().row(),rows.first().row()-1);
}

void TeamsSquadsTreeView::onDownActionTriggered()
{
    if(!isEnabled() || !model || !ui->treeView->selectionModel())return;
    const auto rows=ui->treeView->selectionModel()->selectedRows();
    if(rows.isEmpty() || rows.first().parent().isValid())return;
    model->moveTeam(rows.first().row(),rows.first().row()+1);
}

void TeamsSquadsTreeView::setModel(TeamsSquadsTreeModel *newModel)
{
    model = newModel;
    ui->treeView->setModel(model);
    ui->treeView->expandToDepth(0);
}

QTreeView *TeamsSquadsTreeView::getTreeView()
{
    return ui->treeView;
}
