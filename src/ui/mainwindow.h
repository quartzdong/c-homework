#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "analysis/classification.h"
#include "domain/photocatalog.h"
#include "storage/photorepository.h"

#include <QFutureWatcher>
#include <QHash>
#include <QMainWindow>
#include <QPoint>

class QAction;
class QActionGroup;
class QCloseEvent;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListView;
class QModelIndex;
class QProgressBar;
class QStackedWidget;
class QTableView;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

class AspectRatioLabel;
class PhotoGalleryModel;
class PhotoTableModel;

struct ImportBatchResult
{
    QList<Photo> photos;
    QStringList errors;
};

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;

private slots:
    void createLibrary();
    void importPhotos();
    void importFinished();
    void renameCurrentLibrary();
    void deleteCurrentLibrary();
    void removeSelectedPhotos();
    void openCurrentPhoto();
    void onLibraryChanged(int row);
    void onCategoryChanged();
    void onClassifierChanged(int index);
    void onSortChanged(int index);
    void onSearchChanged(const QString &text);
    void onGallerySelectionChanged();
    void onTableSelectionChanged();
    void onGalleryDoubleClicked(const QModelIndex &index);
    void onTableDoubleClicked(const QModelIndex &index);
    void showLibraryContextMenu(const QPoint &position);
    void showGalleryView();
    void showTableView();
    void focusSearch();

private:
    void createActions();
    void createMenus();
    void createToolBar();
    void createInterface();
    void createStatusArea();
    void applyTheme();
    void loadCatalog();
    void updateLibraryList();
    void rebuildCategoryTree();
    void refreshViews();
    void updateInspector();
    void updateActionState();
    void saveCatalog();
    void selectClassifier(const QString &classifierId);
    void sortPhotos(QList<Photo> &photos) const;
    QStringList selectedPhotoIds() const;
    QString classifyLabel() const;
    const ClassificationStrategy *classifierById(const QString &classifierId) const;

    PhotoCatalog m_catalog;
    PhotoRepository m_repository;
    PhotoGalleryModel *m_galleryModel;
    PhotoTableModel *m_tableModel;
    QFutureWatcher<ImportBatchResult> *m_importWatcher;

    BrightnessClassifier m_brightnessClassifier;
    ColorToneClassifier m_colorClassifier;
    DateClassifier m_dateClassifier;

    QString m_activeLibraryId;
    QString m_activeClassifierId;
    QString m_sortKey;
    QString m_currentPhotoId;
    QString m_selectedCategoryName;
    QStringList m_categoryPhotoIds;
    QString m_importTargetLibraryId;
    bool m_showAllCategory;
    QList<Photo> m_visiblePhotos;

    QAction *m_newLibraryAction;
    QAction *m_importAction;
    QAction *m_openAction;
    QAction *m_removeAction;
    QAction *m_renameLibraryAction;
    QAction *m_deleteLibraryAction;
    QAction *m_exitAction;
    QAction *m_galleryAction;
    QAction *m_tableAction;
    QAction *m_findAction;
    QAction *m_aboutAction;
    QAction *m_brightnessAction;
    QAction *m_colorAction;
    QAction *m_dateAction;
    QActionGroup *m_viewActionGroup;
    QActionGroup *m_classifierActionGroup;

    QListWidget *m_libraryList;
    QToolButton *m_newLibraryButton;
    QTreeWidget *m_categoryTree;
    QLineEdit *m_searchEdit;
    QComboBox *m_classifierCombo;
    QComboBox *m_sortCombo;
    QListView *m_galleryView;
    QTableView *m_tableView;
    QStackedWidget *m_viewStack;
    QStackedWidget *m_contentStack;
    QLabel *m_emptyTitle;
    QLabel *m_emptyHint;
    QLabel *m_collectionTitle;
    QLabel *m_summaryLabel;
    AspectRatioLabel *m_previewLabel;
    QLabel *m_photoTitle;
    QLabel *m_pathLabel;
    QLabel *m_membershipLabel;
    QHash<QString, QLabel *> m_infoValueLabels;
    QLabel *m_statusLabel;
    QLabel *m_storageLabel;
    QProgressBar *m_importProgress;
};

#endif
