#ifndef COUNTRIESEDITORWINDOW_H
#define COUNTRIESEDITORWINDOW_H

#include <QDialog>

class CountriesController;

namespace Ui {
class CountriesEditorWindow;
}

// Host of CountriesEditor.qml. Accepts after the controller saves the draft.
class CountriesEditorWindow : public QDialog
{
    Q_OBJECT

public:
    explicit CountriesEditorWindow(QWidget *parent = nullptr);
    ~CountriesEditorWindow();

    CountriesController *controller() const { return m_controller; }

private:
    Ui::CountriesEditorWindow *ui;
    CountriesController *m_controller;
};

#endif // COUNTRIESEDITORWINDOW_H
