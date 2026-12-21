/**
 * @file mainwindow.h
 * @brief 光影画册主窗口的界面状态与业务协调接口。
 */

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
class QSlider;
class QStackedWidget;
class QTableView;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

class AspectRatioLabel;
class PhotoGalleryModel;
class PhotoTableModel;

/**
 * @struct ImportBatchResult
 * @brief 后台线程分析一批图片后返回的结果包。
 *
 * 线程中只做 QImage 分析，不访问任何 QWidget；回到主线程后再统一写入
 * PhotoCatalog。这样并发逻辑简单，也不会从工作线程修改模型。
 */
struct ImportBatchResult
{
    QList<Photo> photos;
    QStringList errors;
};

/**
 * @brief 连接领域对象、分析服务与 Qt Widgets 的主控制器界面。
 *
 * 类同时承担 MainWindow 和轻量 Presenter 的职责：动作触发后调用业务类，
 * 再把结果交给 Gallery/Table 模型显示。分类阈值、路径判重和 JSON 结构
 * 均不在这里实现，避免界面文件继续膨胀成“所有逻辑一把抓”。
 */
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
    void onThumbnailSizeChanged(int width);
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

    // 业务状态：catalog 是唯一照片数据源，repository 只负责读写。
    PhotoCatalog m_catalog;
    PhotoRepository m_repository;
    PhotoGalleryModel *m_galleryModel;
    PhotoTableModel *m_tableModel;
    QFutureWatcher<ImportBatchResult> *m_importWatcher;

    // 分类器以成员对象持有，窗口只通过 ClassificationStrategy 接口使用。
    BrightnessClassifier m_brightnessClassifier;
    ColorToneClassifier m_colorClassifier;
    DateClassifier m_dateClassifier;

    // 界面选择状态：当前库、分类方式、排序键和选中的照片。
    QString m_activeLibraryId;
    QString m_activeClassifierId;
    QString m_sortKey;
    QString m_currentPhotoId;
    QString m_selectedCategoryName;
    QStringList m_categoryPhotoIds;
    QString m_importTargetLibraryId;
    bool m_showAllCategory;
    QList<Photo> m_visiblePhotos; // 已应用当前分类与搜索条件的显示快照。

    // 菜单和工具栏共用 QAction，避免同一功能存在两套启用状态。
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

    // 左侧导航和中间主视图。QTreeWidget 展示虚拟分类目录，不创建真实文件夹。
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
    QSlider *m_thumbnailSizeSlider;
    QLabel *m_thumbnailSizeLabel;
    QProgressBar *m_importProgress;
};

#endif
