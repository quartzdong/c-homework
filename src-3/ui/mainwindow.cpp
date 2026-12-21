/**
 * @file mainwindow.cpp
 * @brief 光影画册的界面搭建、动作协调和视图状态更新。
 *
 * 阅读这个文件时可以先把握四条主线：
 * 1. createInterface() 只负责把三栏布局搭起来；
 * 2. 导入动作把耗时的图片分析交给后台任务；
 * 3. refreshViews() 根据当前库、分类和搜索条件生成可见照片快照；
 * 4. updateInspector() 只读取选中 Photo，把特征转换成便于阅读的文字。
 *
 * 这样虽然 Qt 界面代码较长，业务规则仍集中在 domain/、analysis/ 和 storage/。
 */

#include "mainwindow.h"

#include "analysis/photoanalyzer.h"
#include "ui/aspectratiolabel.h"
#include "ui/libraryitemdelegate.h"
#include "ui/photogallerymodel.h"
#include "ui/phototablemodel.h"

#include <QAbstractItemView>
#include <QAction>
#include <QActionGroup>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFont>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QImage>
#include <QImageReader>
#include <QInputDialog>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QProgressBar>
#include <QScrollArea>
#include <QSet>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSlider>
#include <QSplitter>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QTableView>
#include <QToolBar>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QUrl>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

#include <algorithm>

namespace {

const int PhotoIdRole = Qt::UserRole + 1;
const int CategoryIdsRole = Qt::UserRole + 2;
const int CategoryNameRole = Qt::UserRole + 3;

QString formattedFileSize(qint64 bytes)
{
    if (bytes < 1024) {
        return QStringLiteral("%1 B").arg(bytes);
    }
    const double kilobytes = double(bytes) / 1024.0;
    if (kilobytes < 1024.0) {
        return QStringLiteral("%1 KB").arg(kilobytes, 0, 'f', 1);
    }
    return QStringLiteral("%1 MB").arg(kilobytes / 1024.0, 0, 'f', 2);
}

QPixmap placeholderPixmap(const QSize &size, const QString &text)
{
    QPixmap pixmap(size);
    pixmap.fill(QColor(QStringLiteral("#303438")));
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QColor(QStringLiteral("#7f8a8b")));
    QFont font = painter.font();
    font.setPointSize(11);
    painter.setFont(font);
    painter.drawText(pixmap.rect(), Qt::AlignCenter, text);
    painter.end();
    return pixmap;
}

QString normalizedJoin(const QStringList &values)
{
    return values.join(QStringLiteral("、"));
}

} // namespace

MainWindow::MainWindow(QWidget *parent)
    : QMainWindow(parent),
      m_galleryModel(new PhotoGalleryModel(this)),
      m_tableModel(new PhotoTableModel(this)),
      m_importWatcher(new QFutureWatcher<ImportBatchResult>(this)),
      m_activeClassifierId(QStringLiteral("brightness")),
      m_sortKey(QStringLiteral("name")),
      m_showAllCategory(true),
      m_newLibraryAction(nullptr),
      m_importAction(nullptr),
      m_openAction(nullptr),
      m_removeAction(nullptr),
      m_renameLibraryAction(nullptr),
      m_deleteLibraryAction(nullptr),
      m_exitAction(nullptr),
      m_galleryAction(nullptr),
      m_tableAction(nullptr),
      m_findAction(nullptr),
      m_aboutAction(nullptr),
      m_brightnessAction(nullptr),
      m_colorAction(nullptr),
      m_dateAction(nullptr),
      m_viewActionGroup(nullptr),
      m_classifierActionGroup(nullptr),
      m_libraryList(nullptr),
      m_newLibraryButton(nullptr),
      m_categoryTree(nullptr),
      m_searchEdit(nullptr),
      m_classifierCombo(nullptr),
      m_sortCombo(nullptr),
      m_galleryView(nullptr),
      m_tableView(nullptr),
      m_viewStack(nullptr),
      m_contentStack(nullptr),
      m_emptyTitle(nullptr),
      m_emptyHint(nullptr),
      m_collectionTitle(nullptr),
      m_summaryLabel(nullptr),
      m_previewLabel(nullptr),
      m_photoTitle(nullptr),
      m_pathLabel(nullptr),
      m_membershipLabel(nullptr),
      m_statusLabel(nullptr),
      m_storageLabel(nullptr),
      m_thumbnailSizeSlider(nullptr),
      m_thumbnailSizeLabel(nullptr),
      m_importProgress(nullptr)
{
    // 先建立动作、菜单和工具栏，再创建界面控件，确保连接动作时目标对象已存在。
    setWindowTitle(QStringLiteral("光影画册 · Photo Atlas"));
    resize(1440, 900);
    setMinimumSize(1080, 680);

    createActions();
    createMenus();
    createToolBar();
    createInterface();
    createStatusArea();
    applyTheme();
    onThumbnailSizeChanged(m_thumbnailSizeSlider->value());

    connect(m_importWatcher, &QFutureWatcher<ImportBatchResult>::finished,
            this, &MainWindow::importFinished);

    // 最后读取已有画册；没有数据文件时 PhotoRepository 会返回空目录。
    loadCatalog();
    updateActionState();
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    saveCatalog();
    QMainWindow::closeEvent(event);
}

void MainWindow::createActions()
{
    // 每个功能只创建一个 QAction，菜单与工具栏复用同一对象和可用状态。
    m_newLibraryAction = new QAction(
        style()->standardIcon(QStyle::SP_FileDialogNewFolder),
        QStringLiteral("新建照片库"), this);
    m_newLibraryAction->setShortcut(QKeySequence::New);

    m_importAction = new QAction(
        style()->standardIcon(QStyle::SP_DialogOpenButton),
        QStringLiteral("导入照片"), this);
    m_importAction->setShortcut(QKeySequence::Open);

    m_openAction = new QAction(QStringLiteral("打开原图"), this);
    m_openAction->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_Return));

    m_removeAction = new QAction(
        style()->standardIcon(QStyle::SP_DialogDiscardButton),
        QStringLiteral("从当前库移除"), this);
    m_removeAction->setShortcut(QKeySequence::Delete);

    m_renameLibraryAction = new QAction(QStringLiteral("重命名照片库"), this);
    m_deleteLibraryAction = new QAction(QStringLiteral("删除照片库"), this);
    m_exitAction = new QAction(QStringLiteral("退出"), this);
    m_exitAction->setShortcut(QKeySequence::Quit);

    m_galleryAction = new QAction(
        style()->standardIcon(QStyle::SP_FileDialogListView),
        QStringLiteral("缩略图"), this);
    m_galleryAction->setCheckable(true);
    m_galleryAction->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_1));

    m_tableAction = new QAction(
        style()->standardIcon(QStyle::SP_FileDialogDetailedView),
        QStringLiteral("属性表格"), this);
    m_tableAction->setCheckable(true);
    m_tableAction->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_2));

    m_findAction = new QAction(QStringLiteral("搜索照片"), this);
    m_findAction->setShortcut(QKeySequence::Find);
    m_aboutAction = new QAction(QStringLiteral("关于光影画册"), this);

    m_brightnessAction = new QAction(QStringLiteral("按影调"), this);
    m_colorAction = new QAction(QStringLiteral("按色调"), this);
    m_dateAction = new QAction(QStringLiteral("按日期"), this);

    m_classifierActionGroup = new QActionGroup(this);
    m_classifierActionGroup->setExclusive(true);
    const QList<QPair<QAction *, QString>> classifiers{
        qMakePair(m_brightnessAction, QStringLiteral("brightness")),
        qMakePair(m_colorAction, QStringLiteral("color")),
        qMakePair(m_dateAction, QStringLiteral("date"))};
    for (const QPair<QAction *, QString> &entry : classifiers) {
        entry.first->setCheckable(true);
        entry.first->setData(entry.second);
        m_classifierActionGroup->addAction(entry.first);
        connect(entry.first, &QAction::triggered, this, [this, entry]() {
            selectClassifier(entry.second);
        });
    }
    m_brightnessAction->setChecked(true);

    m_viewActionGroup = new QActionGroup(this);
    m_viewActionGroup->setExclusive(true);
    m_viewActionGroup->addAction(m_galleryAction);
    m_viewActionGroup->addAction(m_tableAction);
    m_galleryAction->setChecked(true);

    connect(m_newLibraryAction, &QAction::triggered,
            this, &MainWindow::createLibrary);
    connect(m_importAction, &QAction::triggered,
            this, &MainWindow::importPhotos);
    connect(m_openAction, &QAction::triggered,
            this, &MainWindow::openCurrentPhoto);
    connect(m_removeAction, &QAction::triggered,
            this, &MainWindow::removeSelectedPhotos);
    connect(m_renameLibraryAction, &QAction::triggered,
            this, &MainWindow::renameCurrentLibrary);
    connect(m_deleteLibraryAction, &QAction::triggered,
            this, &MainWindow::deleteCurrentLibrary);
    connect(m_exitAction, &QAction::triggered, this, &QWidget::close);
    connect(m_galleryAction, &QAction::triggered,
            this, &MainWindow::showGalleryView);
    connect(m_tableAction, &QAction::triggered,
            this, &MainWindow::showTableView);
    connect(m_findAction, &QAction::triggered,
            this, &MainWindow::focusSearch);
    connect(m_aboutAction, &QAction::triggered, this, [this]() {
        QMessageBox::about(
            this,
            QStringLiteral("关于光影画册"),
            QStringLiteral(
                "<h3>光影画册 · Photo Atlas</h3>"
                "<p>一个使用 Qt 5 与 C++ 编写的本地照片分类画册。</p>"
                "<p>照片只保存原始地址，不创建副本；同一张照片可被多个照片库引用。</p>"
                "<p>分类特征包括影调和色调，并支持按日期建立分类目录。</p>"));
    });
}

void MainWindow::createMenus()
{
    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("文件"));
    fileMenu->addAction(m_newLibraryAction);
    fileMenu->addAction(m_importAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_exitAction);

    QMenu *libraryMenu = menuBar()->addMenu(QStringLiteral("照片库"));
    libraryMenu->addAction(m_renameLibraryAction);
    libraryMenu->addAction(m_deleteLibraryAction);

    QMenu *photoMenu = menuBar()->addMenu(QStringLiteral("照片"));
    photoMenu->addAction(m_openAction);
    photoMenu->addAction(m_removeAction);

    QMenu *classificationMenu = menuBar()->addMenu(QStringLiteral("自动分类"));
    classificationMenu->addAction(m_brightnessAction);
    classificationMenu->addAction(m_colorAction);
    classificationMenu->addAction(m_dateAction);

    QMenu *viewMenu = menuBar()->addMenu(QStringLiteral("视图"));
    viewMenu->addAction(m_galleryAction);
    viewMenu->addAction(m_tableAction);
    viewMenu->addSeparator();
    viewMenu->addAction(m_findAction);

    QMenu *helpMenu = menuBar()->addMenu(QStringLiteral("帮助"));
    helpMenu->addAction(m_aboutAction);
}

void MainWindow::createToolBar()
{
    QToolBar *toolBar = addToolBar(QStringLiteral("主工具栏"));
    toolBar->setObjectName(QStringLiteral("mainToolBar"));
    toolBar->setMovable(false);
    toolBar->setFloatable(false);
    toolBar->setIconSize(QSize(20, 20));
    toolBar->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    toolBar->addAction(m_newLibraryAction);
    toolBar->addAction(m_importAction);
    toolBar->addAction(m_removeAction);
    toolBar->addSeparator();
    toolBar->addAction(m_galleryAction);
    toolBar->addAction(m_tableAction);

    // 缩略图大小滑块只影响当前视图的显示尺寸，不会修改照片文件或数据库记录。
    toolBar->addSeparator();
    QLabel *thumbnailCaption = new QLabel(QStringLiteral("缩略图大小"), toolBar);
    thumbnailCaption->setObjectName(QStringLiteral("toolbarLabel"));
    toolBar->addWidget(thumbnailCaption);

    m_thumbnailSizeSlider = new QSlider(Qt::Horizontal, toolBar);
    m_thumbnailSizeSlider->setObjectName(QStringLiteral("thumbnailSizeSlider"));
    m_thumbnailSizeSlider->setAccessibleName(QStringLiteral("调整缩略图大小"));
    m_thumbnailSizeSlider->setToolTip(QStringLiteral("拖动滑块调整缩略图大小"));
    m_thumbnailSizeSlider->setRange(100, 280);
    m_thumbnailSizeSlider->setValue(188);
    m_thumbnailSizeSlider->setSingleStep(8);
    m_thumbnailSizeSlider->setPageStep(24);
    m_thumbnailSizeSlider->setFixedWidth(170);
    toolBar->addWidget(m_thumbnailSizeSlider);

    m_thumbnailSizeLabel = new QLabel(QStringLiteral("188 px"), toolBar);
    m_thumbnailSizeLabel->setObjectName(QStringLiteral("thumbnailSizeValue"));
    m_thumbnailSizeLabel->setMinimumWidth(48);
    toolBar->addWidget(m_thumbnailSizeLabel);
    connect(m_thumbnailSizeSlider, &QSlider::valueChanged,
            this, &MainWindow::onThumbnailSizeChanged);
}

void MainWindow::createInterface()
{
    // 主窗口采用“左侧导航、中间图片、右侧详情”三栏，用 QSplitter 允许拖动宽度。
    QSplitter *mainSplitter = new QSplitter(Qt::Horizontal, this);
    mainSplitter->setChildrenCollapsible(false);
    setCentralWidget(mainSplitter);

    // 左侧第一部分是照片库列表；库的成员关系由 PhotoCatalog 管理。
    QFrame *leftPanel = new QFrame(mainSplitter);
    leftPanel->setObjectName(QStringLiteral("leftPanel"));
    leftPanel->setMinimumWidth(240);
    leftPanel->setMaximumWidth(360);
    QVBoxLayout *leftLayout = new QVBoxLayout(leftPanel);
    leftLayout->setContentsMargins(18, 18, 14, 16);
    leftLayout->setSpacing(10);

    QLabel *brandLabel = new QLabel(QStringLiteral("PHOTO ATLAS"), leftPanel);
    brandLabel->setObjectName(QStringLiteral("brandLabel"));
    leftLayout->addWidget(brandLabel);
    QLabel *appTitle = new QLabel(QStringLiteral("光影画册"), leftPanel);
    appTitle->setObjectName(QStringLiteral("appTitle"));
    leftLayout->addWidget(appTitle);
    QLabel *appSubtitle = new QLabel(QStringLiteral("本地照片 · 自动分类"), leftPanel);
    appSubtitle->setObjectName(QStringLiteral("appSubtitle"));
    leftLayout->addWidget(appSubtitle);
    leftLayout->addSpacing(12);

    QHBoxLayout *libraryHeader = new QHBoxLayout();
    libraryHeader->setContentsMargins(0, 0, 0, 0);
    QLabel *libraryLabel = new QLabel(QStringLiteral("照片库"), leftPanel);
    libraryLabel->setObjectName(QStringLiteral("sectionLabel"));
    libraryHeader->addWidget(libraryLabel);
    libraryHeader->addStretch();
    m_newLibraryButton = new QToolButton(leftPanel);
    m_newLibraryButton->setText(QStringLiteral("+"));
    m_newLibraryButton->setToolTip(QStringLiteral("新建照片库"));
    m_newLibraryButton->setObjectName(QStringLiteral("addButton"));
    m_newLibraryButton->setFixedSize(28, 28);
    libraryHeader->addWidget(m_newLibraryButton);
    leftLayout->addLayout(libraryHeader);

    m_libraryList = new QListWidget(leftPanel);
    m_libraryList->setObjectName(QStringLiteral("libraryList"));
    m_libraryList->setFrameShape(QFrame::NoFrame);
    m_libraryList->setMinimumHeight(130);
    m_libraryList->setContextMenuPolicy(Qt::CustomContextMenu);
    m_libraryList->setItemDelegate(new LibraryItemDelegate(m_libraryList));
    leftLayout->addWidget(m_libraryList, 2);

    QLabel *categoryLabel = new QLabel(QStringLiteral("自动分类"), leftPanel);
    categoryLabel->setObjectName(QStringLiteral("sectionLabel"));
    leftLayout->addWidget(categoryLabel);
    // 这里的“目录”是自动分类生成的虚拟目录，不会在磁盘上创建文件夹。
    m_categoryTree = new QTreeWidget(leftPanel);
    m_categoryTree->setObjectName(QStringLiteral("categoryTree"));
    m_categoryTree->setFrameShape(QFrame::NoFrame);
    m_categoryTree->setHeaderHidden(true);
    m_categoryTree->setIndentation(16);
    leftLayout->addWidget(m_categoryTree, 5);

    QLabel *pathNotice = new QLabel(
        QStringLiteral("仅记录原图地址\n不会创建照片副本"), leftPanel);
    pathNotice->setObjectName(QStringLiteral("pathNotice"));
    leftLayout->addWidget(pathNotice);

    QFrame *centerPanel = new QFrame(mainSplitter);
    centerPanel->setObjectName(QStringLiteral("centerPanel"));
    QVBoxLayout *centerLayout = new QVBoxLayout(centerPanel);
    centerLayout->setContentsMargins(0, 0, 0, 0);
    centerLayout->setSpacing(0);

    QFrame *centerHeader = new QFrame(centerPanel);
    centerHeader->setObjectName(QStringLiteral("centerHeader"));
    QHBoxLayout *centerHeaderLayout = new QHBoxLayout(centerHeader);
    centerHeaderLayout->setContentsMargins(20, 14, 20, 14);
    centerHeaderLayout->setSpacing(12);
    QVBoxLayout *titleLayout = new QVBoxLayout();
    titleLayout->setSpacing(2);
    m_collectionTitle = new QLabel(QStringLiteral("照片画册"), centerHeader);
    m_collectionTitle->setObjectName(QStringLiteral("collectionTitle"));
    m_summaryLabel = new QLabel(QStringLiteral("选择一个照片库开始"), centerHeader);
    m_summaryLabel->setObjectName(QStringLiteral("summaryLabel"));
    titleLayout->addWidget(m_collectionTitle);
    titleLayout->addWidget(m_summaryLabel);
    centerHeaderLayout->addLayout(titleLayout);
    centerHeaderLayout->addStretch();

    m_searchEdit = new QLineEdit(centerHeader);
    m_searchEdit->setPlaceholderText(QStringLiteral("搜索文件名或路径"));
    m_searchEdit->setClearButtonEnabled(true);
    m_searchEdit->setMinimumWidth(210);
    m_searchEdit->setMaximumWidth(280);
    centerHeaderLayout->addWidget(m_searchEdit);

    QLabel *classifyCaption = new QLabel(QStringLiteral("分类"), centerHeader);
    classifyCaption->setObjectName(QStringLiteral("controlCaption"));
    centerHeaderLayout->addWidget(classifyCaption);
    m_classifierCombo = new QComboBox(centerHeader);
    m_classifierCombo->addItem(QStringLiteral("影调"), QStringLiteral("brightness"));
    m_classifierCombo->addItem(QStringLiteral("色调"), QStringLiteral("color"));
    m_classifierCombo->addItem(QStringLiteral("日期"), QStringLiteral("date"));
    centerHeaderLayout->addWidget(m_classifierCombo);

    QLabel *sortCaption = new QLabel(QStringLiteral("排序"), centerHeader);
    sortCaption->setObjectName(QStringLiteral("controlCaption"));
    centerHeaderLayout->addWidget(sortCaption);
    m_sortCombo = new QComboBox(centerHeader);
    m_sortCombo->addItem(QStringLiteral("文件名"), QStringLiteral("name"));
    m_sortCombo->addItem(QStringLiteral("文件大小"), QStringLiteral("size"));
    m_sortCombo->addItem(QStringLiteral("拍摄日期"), QStringLiteral("date"));
    m_sortCombo->addItem(QStringLiteral("画面亮度"), QStringLiteral("brightness"));
    m_sortCombo->addItem(QStringLiteral("主色调"), QStringLiteral("color"));
    centerHeaderLayout->addWidget(m_sortCombo);

    centerLayout->addWidget(centerHeader);
    // 没有可见照片时显示引导页，有照片时再切换到缩略图或表格页面。
    m_contentStack = new QStackedWidget(centerPanel);
    QWidget *emptyPage = new QWidget(m_contentStack);
    QVBoxLayout *emptyLayout = new QVBoxLayout(emptyPage);
    emptyLayout->setAlignment(Qt::AlignCenter);
    QLabel *emptyIcon = new QLabel(QStringLiteral("◇"), emptyPage);
    emptyIcon->setObjectName(QStringLiteral("emptyIcon"));
    emptyIcon->setAlignment(Qt::AlignCenter);
    m_emptyTitle = new QLabel(QStringLiteral("还没有照片库"), emptyPage);
    m_emptyTitle->setObjectName(QStringLiteral("emptyTitle"));
    m_emptyTitle->setAlignment(Qt::AlignCenter);
    m_emptyHint = new QLabel(
        QStringLiteral("创建照片库后，通过“导入照片”添加本地图片"),
        emptyPage);
    m_emptyHint->setObjectName(QStringLiteral("emptyHint"));
    m_emptyHint->setAlignment(Qt::AlignCenter);
    emptyLayout->addWidget(emptyIcon);
    emptyLayout->addWidget(m_emptyTitle);
    emptyLayout->addWidget(m_emptyHint);

    // 两种视图共享同一份排序后的照片列表，切换视图不会改变当前库数据。
    m_viewStack = new QStackedWidget(m_contentStack);
    m_galleryView = new QListView(m_viewStack);
    m_galleryView->setObjectName(QStringLiteral("galleryView"));
    m_galleryView->setViewMode(QListView::IconMode);
    m_galleryView->setResizeMode(QListView::Adjust);
    m_galleryView->setMovement(QListView::Static);
    m_galleryView->setUniformItemSizes(true);
    m_galleryView->setWordWrap(false);
    m_galleryView->setSpacing(12);
    m_galleryView->setGridSize(PhotoGalleryModel::gridSizeForWidth(188));
    m_galleryView->setIconSize(PhotoGalleryModel::iconSizeForWidth(188));
    m_galleryView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_galleryView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_galleryView->setModel(m_galleryModel);

    m_tableView = new QTableView(m_viewStack);
    m_tableView->setObjectName(QStringLiteral("photoTable"));
    m_tableView->setModel(m_tableModel);
    m_tableView->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_tableView->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tableView->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_tableView->setAlternatingRowColors(true);
    m_tableView->verticalHeader()->setVisible(false);
    m_tableView->verticalHeader()->setDefaultSectionSize(34);
    m_tableView->horizontalHeader()->setStretchLastSection(true);
    m_tableView->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    m_tableView->setColumnWidth(PhotoTableModel::NameColumn, 230);
    m_tableView->setColumnWidth(PhotoTableModel::SizeColumn, 90);
    m_tableView->setColumnWidth(PhotoTableModel::DateColumn, 155);
    m_tableView->setColumnWidth(PhotoTableModel::BrightnessColumn, 90);
    m_tableView->setColumnWidth(PhotoTableModel::ToneColumn, 125);
    m_tableView->setColumnWidth(PhotoTableModel::ColorColumn, 100);

    m_viewStack->addWidget(m_galleryView);
    m_viewStack->addWidget(m_tableView);
    m_contentStack->addWidget(emptyPage);
    m_contentStack->addWidget(m_viewStack);
    centerLayout->addWidget(m_contentStack, 1);

    // 右侧信息栏独立滚动；预览图由 AspectRatioLabel 按侧栏宽度缩放。
    QScrollArea *infoScroll = new QScrollArea(mainSplitter);
    infoScroll->setObjectName(QStringLiteral("infoScroll"));
    infoScroll->setWidgetResizable(true);
    infoScroll->setFrameShape(QFrame::NoFrame);
    infoScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    infoScroll->setMinimumWidth(330);
    infoScroll->setMaximumWidth(440);
    QWidget *infoPanel = new QWidget(infoScroll);
    infoPanel->setObjectName(QStringLiteral("infoPanel"));
    QVBoxLayout *infoLayout = new QVBoxLayout(infoPanel);
    infoLayout->setContentsMargins(22, 22, 22, 22);
    infoLayout->setSpacing(14);

    QHBoxLayout *infoHeadingLayout = new QHBoxLayout();
    infoHeadingLayout->setContentsMargins(0, 0, 0, 0);
    QLabel *infoHeading = new QLabel(QStringLiteral("照片详情"), infoPanel);
    infoHeading->setObjectName(QStringLiteral("infoHeading"));
    QLabel *readOnlyBadge = new QLabel(QStringLiteral("只读"), infoPanel);
    readOnlyBadge->setObjectName(QStringLiteral("readOnlyBadge"));
    infoHeadingLayout->addWidget(infoHeading);
    infoHeadingLayout->addStretch();
    infoHeadingLayout->addWidget(readOnlyBadge);
    infoLayout->addLayout(infoHeadingLayout);

    m_previewLabel = new AspectRatioLabel(infoPanel);
    m_previewLabel->setObjectName(QStringLiteral("previewCanvas"));
    m_previewLabel->setAlignment(Qt::AlignCenter);
    m_previewLabel->setMinimumHeight(270);
    m_previewLabel->setMaximumHeight(270);
    m_previewLabel->setSourcePixmap(
        placeholderPixmap(QSize(320, 240), QStringLiteral("选择照片查看预览")));
    infoLayout->addWidget(m_previewLabel);

    m_photoTitle = new QLabel(QStringLiteral("未选择照片"), infoPanel);
    m_photoTitle->setObjectName(QStringLiteral("photoTitle"));
    m_photoTitle->setWordWrap(true);
    m_photoTitle->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    infoLayout->addWidget(m_photoTitle);

    m_pathLabel = new QLabel(infoPanel);
    m_pathLabel->setObjectName(QStringLiteral("pathLabel"));
    m_pathLabel->setWordWrap(true);
    m_pathLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    m_pathLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    infoLayout->addWidget(m_pathLabel);

    m_membershipLabel = new QLabel(infoPanel);
    m_membershipLabel->setObjectName(QStringLiteral("membershipLabel"));
    m_membershipLabel->setWordWrap(true);
    infoLayout->addWidget(m_membershipLabel);

    QLabel *parametersHeading = new QLabel(QStringLiteral("照片参数"), infoPanel);
    parametersHeading->setObjectName(QStringLiteral("infoSection"));
    infoLayout->addWidget(parametersHeading);

    QFrame *infoCard = new QFrame(infoPanel);
    infoCard->setObjectName(QStringLiteral("infoCard"));
    QFormLayout *infoForm = new QFormLayout(infoCard);
    infoForm->setContentsMargins(14, 12, 14, 12);
    infoForm->setHorizontalSpacing(22);
    infoForm->setVerticalSpacing(11);
    infoForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
    infoForm->setRowWrapPolicy(QFormLayout::WrapLongRows);
    infoForm->setLabelAlignment(Qt::AlignLeft | Qt::AlignTop);
    infoForm->setFormAlignment(Qt::AlignTop);

    const auto addInfoRow =
        [this, infoForm](const QString &key, const QString &caption) {
            QLabel *captionLabel = new QLabel(caption);
            captionLabel->setObjectName(QStringLiteral("infoCaption"));
            QLabel *valueLabel = new QLabel(QStringLiteral("—"));
            valueLabel->setObjectName(QStringLiteral("infoValue"));
            valueLabel->setAlignment(Qt::AlignRight | Qt::AlignTop);
            valueLabel->setWordWrap(true);
            valueLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
            infoForm->addRow(captionLabel, valueLabel);
            m_infoValueLabels.insert(key, valueLabel);
        };

    addInfoRow(QStringLiteral("size"), QStringLiteral("文件大小"));
    addInfoRow(QStringLiteral("dimensions"), QStringLiteral("像素尺寸"));
    addInfoRow(QStringLiteral("date"), QStringLiteral("照片日期"));
    addInfoRow(QStringLiteral("dateSource"), QStringLiteral("日期来源"));
    addInfoRow(QStringLiteral("brightness"), QStringLiteral("平均亮度"));
    addInfoRow(QStringLiteral("distribution"), QStringLiteral("影调分布"));
    addInfoRow(QStringLiteral("tone"), QStringLiteral("影调分类"));
    addInfoRow(QStringLiteral("color"), QStringLiteral("色调分类"));
    addInfoRow(QStringLiteral("hue"), QStringLiteral("主色相"));
    addInfoRow(QStringLiteral("fileState"), QStringLiteral("文件状态"));
    infoLayout->addWidget(infoCard);
    infoLayout->addStretch();

    QLabel *infoFooter = new QLabel(
        QStringLiteral("照片特征由程序在本机分析\n删除库内记录不会删除原始文件"),
        infoPanel);
    infoFooter->setObjectName(QStringLiteral("infoFooter"));
    infoLayout->addWidget(infoFooter);
    infoScroll->setWidget(infoPanel);

    mainSplitter->addWidget(leftPanel);
    mainSplitter->addWidget(centerPanel);
    mainSplitter->addWidget(infoScroll);
    mainSplitter->setStretchFactor(0, 0);
    mainSplitter->setStretchFactor(1, 1);
    mainSplitter->setStretchFactor(2, 0);
    mainSplitter->setSizes(QList<int>() << 270 << 790 << 380);

    connect(m_newLibraryButton, &QToolButton::clicked,
            this, &MainWindow::createLibrary);
    connect(m_libraryList, &QListWidget::currentRowChanged,
            this, &MainWindow::onLibraryChanged);
    connect(m_libraryList, &QListWidget::customContextMenuRequested,
            this, &MainWindow::showLibraryContextMenu);
    connect(m_categoryTree, &QTreeWidget::itemSelectionChanged,
            this, &MainWindow::onCategoryChanged);
    connect(m_classifierCombo,
            static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, &MainWindow::onClassifierChanged);
    connect(m_sortCombo,
            static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this, &MainWindow::onSortChanged);
    connect(m_searchEdit, &QLineEdit::textChanged,
            this, &MainWindow::onSearchChanged);
    connect(m_galleryView, &QListView::doubleClicked,
            this, &MainWindow::onGalleryDoubleClicked);
    connect(m_tableView, &QTableView::doubleClicked,
            this, &MainWindow::onTableDoubleClicked);
    connect(m_galleryView->selectionModel(), &QItemSelectionModel::currentChanged,
            this, &MainWindow::onGallerySelectionChanged);
    connect(m_tableView->selectionModel(), &QItemSelectionModel::currentChanged,
            this, &MainWindow::onTableSelectionChanged);
}

void MainWindow::createStatusArea()
{
    m_statusLabel = new QLabel(QStringLiteral("就绪"), statusBar());
    statusBar()->addWidget(m_statusLabel, 1);

    m_importProgress = new QProgressBar(statusBar());
    m_importProgress->setRange(0, 0);
    m_importProgress->setFixedWidth(150);
    m_importProgress->setTextVisible(false);
    m_importProgress->hide();
    statusBar()->addPermanentWidget(m_importProgress);

    m_storageLabel = new QLabel(QStringLiteral("本地存储"), statusBar());
    m_storageLabel->setObjectName(QStringLiteral("storageLabel"));
    m_storageLabel->setToolTip(m_repository.filePath());
    statusBar()->addPermanentWidget(m_storageLabel);
}

void MainWindow::applyTheme()
{
    // 样式表集中管理颜色和间距，业务控件主要依赖 objectName 匹配，避免逐控件设置。
    setStyleSheet(QStringLiteral(R"(
        QMainWindow, QWidget {
            background: #1f2123;
            color: #e7ebea;
            font-family: "Microsoft YaHei UI";
            font-size: 13px;
        }
        QMenuBar {
            background: #202326;
            border-bottom: 1px solid #34383b;
            padding: 3px 8px;
        }
        QMenuBar::item {
            padding: 6px 10px;
            background: transparent;
        }
        QMenuBar::item:selected {
            background: #33383b;
            border-radius: 4px;
        }
        QMenu {
            background: #282c2f;
            border: 1px solid #42484c;
            padding: 5px;
        }
        QMenu::item {
            padding: 7px 28px 7px 22px;
            border-radius: 4px;
        }
        QMenu::item:selected {
            background: #34514b;
        }
        QToolBar#mainToolBar {
            background: #24272a;
            border: none;
            border-bottom: 1px solid #353a3d;
            padding: 6px 12px;
            spacing: 4px;
        }
        QToolBar QToolButton {
            color: #e7ebea;
            background: transparent;
            border: 1px solid transparent;
            border-radius: 5px;
            padding: 6px 9px;
        }
        QToolBar QToolButton:hover, QToolButton#addButton:hover {
            background: #343a3d;
            border-color: #465056;
        }
        QToolBar QToolButton:pressed, QToolBar QToolButton:checked {
            background: #33504a;
            border-color: #568f83;
        }
        QToolBar::separator {
            background: #42484b;
            width: 1px;
            margin: 5px 8px;
        }
        QToolBar QLabel#toolbarLabel {
            color: #aab4b3;
            padding: 0 4px 0 3px;
        }
        QLabel#thumbnailSizeValue {
            color: #9ed8ca;
            font-size: 11px;
            padding-right: 4px;
        }
        QSlider#thumbnailSizeSlider {
            background: transparent;
            min-height: 26px;
        }
        QSlider#thumbnailSizeSlider::groove:horizontal {
            height: 4px;
            background: #151719;
            border: 1px solid #454c50;
            border-radius: 2px;
        }
        QSlider#thumbnailSizeSlider::sub-page:horizontal {
            background: #62b9a5;
            border-radius: 2px;
        }
        QSlider#thumbnailSizeSlider::handle:horizontal {
            width: 14px;
            margin: -7px 0;
            background: #d9f2ec;
            border: 1px solid #67beaa;
            border-radius: 7px;
        }
        QSlider#thumbnailSizeSlider::handle:horizontal:hover {
            background: #ffffff;
            border-color: #8bd6c4;
        }
        QFrame#leftPanel {
            background: #25282b;
            border-right: 1px solid #3a3f42;
        }
        QFrame#centerPanel {
            background: #1f2123;
        }
        QFrame#centerHeader {
            background: #272a2d;
            border-bottom: 1px solid #393e42;
        }
        QLabel#brandLabel {
            color: #79c4b1;
            font-size: 10px;
            letter-spacing: 2px;
        }
        QLabel#appTitle {
            color: #f4f7f6;
            font-size: 25px;
            font-weight: 600;
        }
        QLabel#appSubtitle {
            color: #8f9899;
            font-size: 12px;
        }
        QLabel#sectionLabel {
            color: #a9b2b2;
            font-size: 11px;
            font-weight: 600;
            letter-spacing: 1px;
        }
        QLabel#collectionTitle {
            color: #f3f6f5;
            font-size: 19px;
            font-weight: 600;
        }
        QLabel#summaryLabel, QLabel#controlCaption {
            color: #899294;
            font-size: 11px;
        }
        QLabel#pathNotice, QLabel#infoFooter {
            color: #939d9e;
            background: #202326;
            border: 1px solid #33383b;
            border-radius: 7px;
            padding: 9px;
            font-size: 12px;
        }
        QLabel#emptyIcon {
            color: #5bb8a3;
            font-size: 44px;
        }
        QLabel#emptyTitle {
            color: #e7ebea;
            font-size: 20px;
            font-weight: 600;
        }
        QLabel#emptyHint {
            color: #858e90;
            padding-top: 6px;
        }
        QLabel#previewCanvas {
            background: #17191b;
            border: 1px solid #4a5256;
            border-radius: 10px;
            color: #a5afb0;
            font-size: 13px;
        }
        QLabel#photoTitle {
            color: #ffffff;
            font-size: 20px;
            font-weight: 600;
        }
        QLabel#pathLabel {
            color: #a3dfd1;
            background: #1a1e20;
            border: 1px solid #394145;
            border-radius: 6px;
            padding: 9px;
            font-size: 12px;
        }
        QLabel#membershipLabel {
            color: #f2d79b;
            background: #3a3121;
            border: 1px solid #79643d;
            border-radius: 6px;
            padding: 9px;
            font-size: 12px;
        }
        QLabel#infoHeading {
            color: #f7faf9;
            font-size: 18px;
            font-weight: 600;
        }
        QLabel#readOnlyBadge {
            color: #9ed8ca;
            background: #263a35;
            border: 1px solid #41665d;
            border-radius: 9px;
            padding: 2px 9px;
            font-size: 10px;
        }
        QLabel#infoSection {
            color: #c4cdcb;
            font-size: 12px;
            font-weight: 600;
            letter-spacing: 1px;
            padding-top: 3px;
        }
        QFrame#infoCard {
            background: #2a2f32;
            border: 1px solid #41484c;
            border-radius: 8px;
        }
        QLabel#infoCaption {
            color: #adb7b6;
            font-size: 12px;
        }
        QLabel#infoValue {
            color: #f5f8f7;
            font-size: 13px;
            font-weight: 500;
        }
        QLabel#storageLabel {
            color: #7f898b;
            padding: 0 8px;
        }
        QWidget#infoPanel {
            background: #23272a;
        }
        QScrollArea#infoScroll {
            background: #23272a;
            border-left: 1px solid #3b4144;
        }
        QLabel#previewCanvas {
            padding: 4px;
        }
        QListWidget, QTreeWidget {
            background: transparent;
            border: none;
            outline: none;
        }
        QListWidget#libraryList::item {
            padding: 9px 10px;
            margin: 2px 0;
            border-radius: 6px;
            color: #c9cecd;
        }
        QListWidget#libraryList::item:hover {
            background: #303538;
        }
        QListWidget#libraryList::item:selected {
            background: #315047;
            color: #f3faf7;
            border-left: 3px solid #64c4ad;
        }
        QTreeWidget#categoryTree::item {
            padding: 6px 5px;
            color: #bdc4c3;
            border-radius: 4px;
        }
        QTreeWidget#categoryTree::item:hover {
            background: #303538;
        }
        QTreeWidget#categoryTree::item:selected {
            background: #34453f;
            color: #8ed5c2;
        }
        QToolButton#addButton {
            background: #303538;
            color: #9ad5c7;
            border: 1px solid #42494c;
            border-radius: 6px;
            font-size: 17px;
        }
        QLineEdit, QComboBox {
            background: #1e2123;
            color: #e5eae9;
            border: 1px solid #41474b;
            border-radius: 6px;
            padding: 6px 9px;
            min-height: 20px;
            selection-background-color: #376f62;
        }
        QLineEdit:focus, QComboBox:focus {
            border-color: #68b9a7;
        }
        QComboBox::drop-down {
            border: none;
            width: 22px;
        }
        QComboBox QAbstractItemView {
            background: #292d30;
            border: 1px solid #444b4f;
            selection-background-color: #39695e;
        }
        QListView, QTableView {
            background: #1f2123;
            border: none;
            outline: none;
        }
        QListView#galleryView {
            padding: 16px;
        }
        QListView#galleryView::item {
            background: #292d30;
            border: 1px solid #383e41;
            border-radius: 8px;
            padding: 8px;
            color: #c8cecd;
        }
        QListView#galleryView::item:hover {
            background: #30373a;
            border-color: #4d595d;
        }
        QListView#galleryView::item:selected {
            background: #30443e;
            border: 1px solid #67b9a6;
            color: #f5faf8;
        }
        QTableView#photoTable {
            background: #1f2123;
            alternate-background-color: #24282b;
            selection-background-color: #315047;
            selection-color: #ffffff;
            gridline-color: #34393c;
        }
        QTableView#photoTable::item {
            padding: 5px;
        }
        QHeaderView::section {
            background: #2b2f32;
            color: #9fa8a8;
            border: none;
            border-right: 1px solid #3a3f42;
            border-bottom: 1px solid #42484c;
            padding: 9px 8px;
            font-size: 11px;
            font-weight: 600;
        }
        QStatusBar {
            background: #24272a;
            border-top: 1px solid #383d40;
            color: #8e9899;
        }
        QProgressBar {
            background: #1b1e20;
            border: 1px solid #41474a;
            border-radius: 4px;
            max-height: 10px;
        }
        QProgressBar::chunk {
            background: #62b9a5;
            border-radius: 3px;
        }
        QSplitter::handle {
            background: #161819;
            width: 2px;
        }
        QScrollBar:vertical {
            background: #202326;
            width: 11px;
            margin: 0;
        }
        QScrollBar::handle:vertical {
            background: #495155;
            min-height: 28px;
            border-radius: 5px;
            margin: 2px;
        }
        QScrollBar::handle:vertical:hover {
            background: #617075;
        }
        QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical {
            height: 0;
        }
    )"));
}

void MainWindow::loadCatalog()
{
    QString error;
    if (!m_repository.load(m_catalog, &error)) {
        QMessageBox::critical(this, QStringLiteral("无法载入画册"), error);
        m_statusLabel->setText(QStringLiteral("数据载入失败"));
        return;
    }

    m_storageLabel->setToolTip(m_repository.filePath());
    updateLibraryList();
}

void MainWindow::createLibrary()
{
    if (m_importWatcher->isRunning()) {
        return;
    }

    bool accepted = false;
    const QString suggested =
        QStringLiteral("照片库 %1").arg(m_catalog.libraryCount() + 1);
    const QString name = QInputDialog::getText(
        this,
        QStringLiteral("新建照片库"),
        QStringLiteral("库名称："),
        QLineEdit::Normal,
        suggested,
        &accepted);
    if (!accepted) {
        return;
    }

    // 重名检查在 PhotoCatalog 中完成，界面只负责显示失败原因。
    const QString newLibraryId = m_catalog.createLibrary(name);
    if (newLibraryId.isEmpty()) {
        QMessageBox::warning(
            this,
            QStringLiteral("无法创建"),
            QStringLiteral("库名称不能为空，也不能与已有照片库重名。"));
        return;
    }

    m_activeLibraryId = newLibraryId;
    m_currentPhotoId.clear();
    m_categoryPhotoIds.clear();
    m_selectedCategoryName.clear();
    m_showAllCategory = true;
    saveCatalog();
    updateLibraryList();
    m_statusLabel->setText(QStringLiteral("已创建照片库：%1").arg(name.trimmed()));
}

void MainWindow::importPhotos()
{
    if (m_importWatcher->isRunning()) {
        return;
    }
    if (m_activeLibraryId.isEmpty()) {
        createLibrary();
        if (m_activeLibraryId.isEmpty()) {
            return;
        }
    }

    QString startDirectory =
        QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    if (startDirectory.isEmpty()) {
        startDirectory = QDir::homePath();
    }
    const QStringList paths = QFileDialog::getOpenFileNames(
        this,
        QStringLiteral("导入照片到“%1”")
            .arg(m_catalog.libraryName(m_activeLibraryId)),
        startDirectory,
        QStringLiteral(
            "图片文件 (*.jpg *.jpeg *.png *.bmp *.gif *.webp *.tif *.tiff);;"
            "所有文件 (*.*)"));
    if (paths.isEmpty()) {
        return;
    }

    m_importTargetLibraryId = m_activeLibraryId;
    m_importProgress->show();
    m_statusLabel->setText(
        QStringLiteral("正在分析 %1 张照片，界面仍可继续操作…").arg(paths.size()));
    updateActionState();

    // 图片解码和像素扫描放在 QtConcurrent 线程池，主线程继续响应拖动和切换库。
    // lambda 捕获 paths 的值拷贝，不访问 MainWindow，符合工作线程安全约束。
    const QFuture<ImportBatchResult> future =
        QtConcurrent::run([paths]() {
            ImportBatchResult batch;
            for (const QString &path : paths) {
                QString error;
                const Photo photo = PhotoAnalyzer::analyze(path, &error);
                if (error.isEmpty()) {
                    batch.photos.append(photo);
                } else {
                    batch.errors.append(
                        QStringLiteral("%1：%2")
                            .arg(QFileInfo(path).fileName(), error));
                }
            }
            return batch;
        });
    m_importWatcher->setFuture(future);
}

void MainWindow::importFinished()
{
    // finished 信号在 GUI 线程触发，因此这里可以安全更新 catalog 和模型。
    const ImportBatchResult result = m_importWatcher->result();
    int addedCount = 0;
    int duplicateCount = 0;

    // addPhoto 会按规范化路径复用已有资产；比较导入前后成员数量可以区分
    // “新加入当前库”和“该库已存在同一文件”。
    for (const Photo &photo : result.photos) {
        const int before = m_catalog.libraryPhotoCount(m_importTargetLibraryId);
        const QString photoId =
            m_catalog.addPhoto(photo, m_importTargetLibraryId);
        if (photoId.isEmpty()) {
            continue;
        }
        const int after = m_catalog.libraryPhotoCount(m_importTargetLibraryId);
        if (after > before) {
            ++addedCount;
        } else {
            ++duplicateCount;
        }
    }

    m_importProgress->hide();
    m_importTargetLibraryId.clear();
    saveCatalog();
    updateLibraryList();

    m_statusLabel->setText(
        QStringLiteral("导入完成：新增 %1 张，已存在 %2 张，失败 %3 张")
            .arg(addedCount)
            .arg(duplicateCount)
            .arg(result.errors.size()));
    updateActionState();

    if (!result.errors.isEmpty()) {
        QString details = result.errors.mid(0, 8).join(QStringLiteral("\n"));
        if (result.errors.size() > 8) {
            details.append(QStringLiteral("\n…"));
        }
        QMessageBox::warning(
            this,
            QStringLiteral("部分照片未能导入"),
            details);
    }
}

void MainWindow::renameCurrentLibrary()
{
    if (m_activeLibraryId.isEmpty() || m_importWatcher->isRunning()) {
        return;
    }

    bool accepted = false;
    const QString currentName = m_catalog.libraryName(m_activeLibraryId);
    const QString newName = QInputDialog::getText(
        this,
        QStringLiteral("重命名照片库"),
        QStringLiteral("新名称："),
        QLineEdit::Normal,
        currentName,
        &accepted);
    // 用户取消或未改变名称时直接返回，避免无意义地触发一次磁盘保存。
    if (!accepted || newName.trimmed() == currentName) {
        return;
    }
    if (!m_catalog.renameLibrary(m_activeLibraryId, newName)) {
        QMessageBox::warning(
            this,
            QStringLiteral("无法重命名"),
            QStringLiteral("库名称不能为空，也不能与已有照片库重名。"));
        return;
    }

    saveCatalog();
    updateLibraryList();
    m_statusLabel->setText(QStringLiteral("照片库已重命名"));
}

void MainWindow::deleteCurrentLibrary()
{
    if (m_activeLibraryId.isEmpty() || m_importWatcher->isRunning()) {
        return;
    }

    const QString libraryName = m_catalog.libraryName(m_activeLibraryId);
    // 删除前明确说明只删库与成员关系，避免用户把“删除照片库”误解为删原图。
    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        QStringLiteral("删除照片库"),
        QStringLiteral(
            "确定删除照片库“%1”吗？\n\n"
            "只会删除库与照片的关联，不会删除原始照片；"
            "其他库中的同一张照片不受影响。")
            .arg(libraryName),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }

    // removeLibrary 只删除库记录。PhotoCatalog 中的照片资产仍可被其他库引用。
    m_catalog.removeLibrary(m_activeLibraryId);
    m_activeLibraryId.clear();
    m_currentPhotoId.clear();
    saveCatalog();
    updateLibraryList();
    m_statusLabel->setText(QStringLiteral("已删除照片库：%1").arg(libraryName));
}

void MainWindow::removeSelectedPhotos()
{
    if (m_activeLibraryId.isEmpty() || m_importWatcher->isRunning()) {
        return;
    }

    const QStringList ids = selectedPhotoIds();
    if (ids.isEmpty()) {
        return;
    }

    QString sharedNotice;
    if (ids.size() == 1) {
        const QStringList containing =
            m_catalog.librariesContaining(ids.first());
        if (containing.size() > 1) {
            sharedNotice = QStringLiteral(
                "\n\n这张照片同时存在于：%1。")
                .arg(normalizedJoin(containing));
        }
    }

    const QMessageBox::StandardButton answer = QMessageBox::question(
        this,
        QStringLiteral("从当前库移除"),
        QStringLiteral(
            "从当前库移除 %1 张照片？\n"
            "只删除库内记录，不会删除原始文件。%2")
            .arg(ids.size())
            .arg(sharedNotice),
        QMessageBox::Yes | QMessageBox::No,
        QMessageBox::No);
    if (answer != QMessageBox::Yes) {
        return;
    }

    // 用户在界面上看到“移除”，实际只删除当前库的 membership，不碰磁盘文件。
    for (const QString &photoId : ids) {
        m_catalog.removePhotoFromLibrary(m_activeLibraryId, photoId);
    }
    m_currentPhotoId.clear();
    saveCatalog();
    rebuildCategoryTree();
    refreshViews();
    updateLibraryList();
    m_statusLabel->setText(
        QStringLiteral("已从当前库移除 %1 张照片，原文件未删除").arg(ids.size()));
}

void MainWindow::openCurrentPhoto()
{
    if (m_currentPhotoId.isEmpty()) {
        return;
    }
    const Photo photo = m_catalog.photoById(m_currentPhotoId);
    if (photo.path().isEmpty() || !photo.isFileAvailable()) {
        QMessageBox::warning(
            this,
            QStringLiteral("文件不可用"),
            QStringLiteral("原始照片已被移动或删除：\n%1").arg(photo.path()));
        return;
    }
    // 双击与菜单统一走 QDesktopServices，让系统决定用什么图片查看器打开。
    if (!QDesktopServices::openUrl(QUrl::fromLocalFile(photo.path()))) {
        QMessageBox::warning(
            this,
            QStringLiteral("无法打开照片"),
            QStringLiteral("系统没有可用的图片查看程序。"));
    }
}

void MainWindow::onLibraryChanged(int row)
{
    // 程序重建库列表时也可能短暂传入 -1，此时把界面退回到无选中状态。
    if (row < 0 || !m_libraryList->item(row)) {
        m_activeLibraryId.clear();
        m_currentPhotoId.clear();
        m_selectedCategoryName.clear();
        m_categoryPhotoIds.clear();
        m_showAllCategory = true;
        rebuildCategoryTree();
        refreshViews();
        updateActionState();
        return;
    }

    m_activeLibraryId =
        m_libraryList->item(row)->data(Qt::UserRole).toString();
    m_currentPhotoId.clear();
    m_selectedCategoryName.clear();
    m_categoryPhotoIds.clear();
    m_showAllCategory = true;
    rebuildCategoryTree();
    refreshViews();
    updateActionState();
}

void MainWindow::onCategoryChanged()
{
    QTreeWidgetItem *item = m_categoryTree->currentItem();
    if (!item) {
        return;
    }

    // 根节点“自动分类”没有 CategoryNameRole，只承担展开/折叠职责。
    const QString categoryName = item->data(0, CategoryNameRole).toString();
    if (categoryName.isEmpty()) {
        return;
    }

    m_selectedCategoryName = categoryName;
    m_categoryPhotoIds = item->data(0, CategoryIdsRole).toStringList();
    m_showAllCategory = m_categoryPhotoIds.isEmpty();
    refreshViews();
}

void MainWindow::onClassifierChanged(int index)
{
    if (index < 0) {
        return;
    }
    // combo 保存内部 id（例如 brightness），用户真正看到的只是中文显示名。
    selectClassifier(m_classifierCombo->itemData(index).toString());
}

void MainWindow::onSortChanged(int index)
{
    if (index < 0) {
        return;
    }
    m_sortKey = m_sortCombo->itemData(index).toString();
    refreshViews();
}

void MainWindow::onSearchChanged(const QString &text)
{
    Q_UNUSED(text)
    // 每次输入都基于完整库数据重新筛选，不在上次结果上叠加，避免退格后无法恢复。
    refreshViews();
}

void MainWindow::onGallerySelectionChanged()
{
    const QModelIndex current = m_galleryView->currentIndex();
    if (!current.isValid()) {
        m_currentPhotoId.clear();
    } else {
    // 列表显示的是副本；只记录 Photo ID，后续详情和操作再次从 Catalog 查真实对象。
    m_currentPhotoId = current.data(PhotoGalleryModel::PhotoIdRole).toString();
    }
    updateInspector();
    updateActionState();
}

void MainWindow::onTableSelectionChanged()
{
    const QModelIndex current = m_tableView->currentIndex();
    if (!current.isValid()) {
        m_currentPhotoId.clear();
    } else {
        m_currentPhotoId = current.data(Qt::UserRole).toString();
    }
    updateInspector();
    updateActionState();
}

void MainWindow::onGalleryDoubleClicked(const QModelIndex &index)
{
    if (index.isValid()) {
        m_currentPhotoId =
            index.data(PhotoGalleryModel::PhotoIdRole).toString();
        openCurrentPhoto();
    }
}

void MainWindow::onTableDoubleClicked(const QModelIndex &index)
{
    if (index.isValid()) {
        m_currentPhotoId = index.data(Qt::UserRole).toString();
        openCurrentPhoto();
    }
}

void MainWindow::onThumbnailSizeChanged(int width)
{
    if (!m_thumbnailSizeSlider || !m_thumbnailSizeLabel || !m_galleryView) {
        // 工具栏在界面主体之前创建，构造期间尚未得到视图对象时先忽略一次通知。
        return;
    }

    const QSize iconSize = PhotoGalleryModel::iconSizeForWidth(width);
    m_galleryView->setIconSize(iconSize);
    m_galleryView->setGridSize(
        PhotoGalleryModel::gridSizeForWidth(iconSize.width()));
    m_thumbnailSizeLabel->setText(
        QStringLiteral("%1 px").arg(iconSize.width()));

    // IconMode 的条目由视图按网格重新布局；doItemsLayout 可立即应用新尺寸。
    m_galleryView->doItemsLayout();
}

void MainWindow::showLibraryContextMenu(const QPoint &position)
{
    // 右键先选中对应库，再弹出操作菜单，避免误改另一个库。
    QListWidgetItem *item = m_libraryList->itemAt(position);
    if (!item) {
        return;
    }

    m_libraryList->setCurrentItem(item);
    QMenu menu(this);
    QAction *renameAction =
        menu.addAction(QStringLiteral("重命名照片库"));
    QAction *deleteAction =
        menu.addAction(QStringLiteral("删除照片库"));
    renameAction->setEnabled(!m_importWatcher->isRunning());
    deleteAction->setEnabled(!m_importWatcher->isRunning());

    QAction *chosen = menu.exec(m_libraryList->viewport()->mapToGlobal(position));
    if (chosen == renameAction) {
        renameCurrentLibrary();
    } else if (chosen == deleteAction) {
        deleteCurrentLibrary();
    }
}

void MainWindow::showGalleryView()
{
    m_viewStack->setCurrentIndex(0);
    m_galleryAction->setChecked(true);
    // 视图切换后恢复当前选中照片，让用户继续查看右栏而不是自动跳回第一张。
    if (!m_currentPhotoId.isEmpty()) {
        const int row = m_galleryModel->rowForId(m_currentPhotoId);
        if (row >= 0) {
            m_galleryView->setCurrentIndex(m_galleryModel->index(row, 0));
        }
    }
    updateActionState();
}

void MainWindow::showTableView()
{
    m_viewStack->setCurrentIndex(1);
    m_tableAction->setChecked(true);
    // 表格与缩略图模型顺序相同，因此同一个 Photo ID 可以无转换地定位。
    if (!m_currentPhotoId.isEmpty()) {
        const int row = m_tableModel->rowForId(m_currentPhotoId);
        if (row >= 0) {
            m_tableView->setCurrentIndex(m_tableModel->index(row, 0));
        }
    }
    updateActionState();
}

void MainWindow::focusSearch()
{
    // Ctrl+F 只把焦点放到搜索框并选中旧关键词，不立即清空，方便修改查询。
    m_searchEdit->setFocus();
    m_searchEdit->selectAll();
}

void MainWindow::updateLibraryList()
{
    // 列表刷新期间屏蔽 currentRowChanged，防止清空和重建过程中多次触发筛选。
    QString preferredId = m_activeLibraryId;
    if (preferredId.isEmpty() && m_catalog.libraryCount() > 0) {
        preferredId = m_catalog.libraryIds().first();
    }

    {
        const QSignalBlocker blocker(m_libraryList);
        m_libraryList->clear();
        const QStringList ids = m_catalog.libraryIds();
        for (const QString &libraryId : ids) {
            const QString name = m_catalog.libraryName(libraryId);
            const int count = m_catalog.libraryPhotoCount(libraryId);
            QListWidgetItem *item = new QListWidgetItem();
            item->setData(Qt::DisplayRole, name);
            item->setData(LibraryItemDelegate::CountRole, QString::number(count));
            item->setData(Qt::UserRole, libraryId);
            item->setSizeHint(QSize(0, 54));
            item->setToolTip(
                QStringLiteral("%1\n%2 张照片").arg(name).arg(count));
            m_libraryList->addItem(item);
        }

        int selectedRow = -1;
        for (int row = 0; row < m_libraryList->count(); ++row) {
            if (m_libraryList->item(row)->data(Qt::UserRole).toString()
                == preferredId) {
                selectedRow = row;
                break;
            }
        }
        if (selectedRow < 0 && m_libraryList->count() > 0) {
            selectedRow = 0;
        }
        m_libraryList->setCurrentRow(selectedRow);
    }

    onLibraryChanged(m_libraryList->currentRow());
}

void MainWindow::rebuildCategoryTree()
{
    {
        // 从 PhotoCatalog 读取当前库快照，再交给策略对象生成“分类名→ID列表”。
        const QSignalBlocker blocker(m_categoryTree);
        m_categoryTree->clear();
        if (m_activeLibraryId.isEmpty()) {
            return;
        }

        const QList<Photo> photos =
            m_catalog.photosForLibrary(m_activeLibraryId);
        QTreeWidgetItem *root =
            new QTreeWidgetItem(m_categoryTree, QStringList() << QStringLiteral("自动分类"));
        QFont rootFont = root->font(0);
        rootFont.setBold(true);
        root->setFont(0, rootFont);
        root->setFlags(root->flags() & ~Qt::ItemIsSelectable);

        QTreeWidgetItem *allItem =
            new QTreeWidgetItem(root, QStringList()
                                      << QStringLiteral("全部照片  %1").arg(photos.size()));
        allItem->setData(0, CategoryIdsRole, QStringList());
        allItem->setData(0, CategoryNameRole, QStringLiteral("全部照片"));

        const ClassificationStrategy *strategy =
            classifierById(m_activeClassifierId);
        const QMap<QString, QStringList> groups =
            strategy ? strategy->classify(photos) : QMap<QString, QStringList>();
        for (auto iterator = groups.constBegin(); iterator != groups.constEnd();
             ++iterator) {
            QTreeWidgetItem *groupItem =
                new QTreeWidgetItem(
                    root,
                    QStringList()
                        << QStringLiteral("%1  %2")
                               .arg(iterator.key())
                               .arg(iterator.value().size()));
            groupItem->setData(0, CategoryIdsRole, iterator.value());
            groupItem->setData(0, CategoryNameRole, iterator.key());
        }

        root->setExpanded(true);
        m_categoryTree->setCurrentItem(allItem);
        m_selectedCategoryName = QStringLiteral("全部照片");
        m_categoryPhotoIds.clear();
        m_showAllCategory = true;
    }
}

void MainWindow::refreshViews()
{
    // 顺序很重要：先取当前库，再叠加搜索，再叠加分类，最后按用户排序。
    // m_visiblePhotos 保存这一轮的显示结果，状态栏数量与模型内容因此一致。
    QString previousPhotoId = m_currentPhotoId;
    QList<Photo> photos;
    if (!m_activeLibraryId.isEmpty()) {
        photos = m_catalog.photosForLibrary(m_activeLibraryId);
    }

    const QString searchText = m_searchEdit->text().trimmed();
    if (!searchText.isEmpty()) {
        QList<Photo> searched;
        for (const Photo &photo : photos) {
            if (photo.fileName().contains(searchText, Qt::CaseInsensitive)
                || photo.path().contains(searchText, Qt::CaseInsensitive)) {
                searched.append(photo);
            }
        }
        photos = searched;
    }

    // QSet 用于把分类器返回的 ID 列表变成 O(1) 过滤判断；显示顺序仍由原列表决定。
    if (!m_showAllCategory && !m_categoryPhotoIds.isEmpty()) {
        const QSet<QString> allowed =
            QSet<QString>::fromList(m_categoryPhotoIds);
        QList<Photo> filtered;
        for (const Photo &photo : photos) {
            if (allowed.contains(photo.id())) {
                filtered.append(photo);
            }
        }
        photos = filtered;
    }

    sortPhotos(photos);
    m_visiblePhotos = photos;
    m_galleryModel->setPhotos(photos);
    m_tableModel->setPhotos(photos);

    if (photos.isEmpty()) {
        m_contentStack->setCurrentIndex(0);
        if (m_activeLibraryId.isEmpty()) {
            m_emptyTitle->setText(QStringLiteral("还没有照片库"));
            m_emptyHint->setText(QStringLiteral("新建一个照片库，再导入本地照片"));
        } else if (!searchText.isEmpty()) {
            m_emptyTitle->setText(QStringLiteral("没有找到匹配照片"));
            m_emptyHint->setText(QStringLiteral("尝试缩短关键词，或清空搜索框"));
        } else if (m_catalog.libraryPhotoCount(m_activeLibraryId) == 0) {
            m_emptyTitle->setText(QStringLiteral("这个库还是空的"));
            m_emptyHint->setText(QStringLiteral("点击“导入照片”添加第一组照片"));
        } else {
            m_emptyTitle->setText(QStringLiteral("当前分类没有照片"));
            m_emptyHint->setText(QStringLiteral("切换左侧分类或更换分类方式"));
        }
    } else {
        m_contentStack->setCurrentIndex(1);
    }

    // 模型 reset 后会取消选择。这里尝试恢复原照片，找不到则选第一张。
    int selectedRow = -1;
    if (!previousPhotoId.isEmpty()) {
        selectedRow = m_galleryModel->rowForId(previousPhotoId);
        if (selectedRow < 0) {
            selectedRow = m_tableModel->rowForId(previousPhotoId);
        }
    }
    if (selectedRow < 0 && !photos.isEmpty()) {
        selectedRow = 0;
    }

    if (selectedRow >= 0) {
        const QSignalBlocker galleryBlocker(m_galleryView->selectionModel());
        const QSignalBlocker tableBlocker(m_tableView->selectionModel());
        m_galleryView->setCurrentIndex(
            m_galleryModel->index(selectedRow, 0));
        m_tableView->setCurrentIndex(
            m_tableModel->index(selectedRow, 0));
        m_currentPhotoId = photos.at(selectedRow).id();
    } else {
        m_currentPhotoId.clear();
    }

    const QString libraryName = m_catalog.libraryName(m_activeLibraryId);
    const QString shownCategory = m_selectedCategoryName.isEmpty()
        ? QStringLiteral("全部照片")
        : m_selectedCategoryName;
    m_collectionTitle->setText(libraryName.isEmpty()
                                   ? QStringLiteral("照片画册")
                                   : libraryName);
    m_summaryLabel->setText(
        QStringLiteral("%1 · %2 张 · 自动分类：%3")
            .arg(shownCategory)
            .arg(photos.size())
            .arg(classifyLabel()));
    if (!photos.isEmpty()) {
        m_statusLabel->setText(
            QStringLiteral("显示 %1 张照片").arg(photos.size()));
    }

    updateInspector();
    updateActionState();
}

void MainWindow::updateInspector()
{
    // 信息栏只展示 Photo 内容和缓存结果，不重新分析原图，避免选中时卡顿。
    const Photo photo = m_catalog.photoById(m_currentPhotoId);
    if (m_currentPhotoId.isEmpty() || photo.path().isEmpty()) {
        m_previewLabel->setSourcePixmap(
            placeholderPixmap(QSize(340, 260), QStringLiteral("选择照片查看预览")));
        m_photoTitle->setText(QStringLiteral("尚未选择照片"));
        m_pathLabel->setText(QStringLiteral("从中间区域选择一张照片"));
        m_membershipLabel->clear();
        for (QLabel *valueLabel : m_infoValueLabels) {
            valueLabel->setText(QStringLiteral("—"));
            valueLabel->setStyleSheet(QString());
        }
        return;
    }

    m_photoTitle->setText(photo.fileName());
    m_pathLabel->setText(photo.path());
    const QStringList containing = m_catalog.librariesContaining(photo.id());
    m_membershipLabel->setText(
        QStringLiteral("被 %1 个库引用：%2")
            .arg(containing.size())
            .arg(normalizedJoin(containing)));

    // 预览按侧栏可用大小缩小读取；AspectRatioLabel 再保证最终显示不变形。
    QImageReader reader(photo.path());
    reader.setAutoTransform(true);
    if (reader.canRead()) {
        QSize targetSize = reader.size();
        if (targetSize.isValid() && !targetSize.isEmpty()) {
            targetSize.scale(QSize(600, 430), Qt::KeepAspectRatio);
            reader.setScaledSize(targetSize);
        }
        const QImage image = reader.read();
        if (!image.isNull()) {
            m_previewLabel->setSourcePixmap(QPixmap::fromImage(image));
        } else {
            m_previewLabel->setSourcePixmap(
                placeholderPixmap(QSize(330, 230), QStringLiteral("预览失败")));
        }
    } else {
        m_previewLabel->setSourcePixmap(
            placeholderPixmap(QSize(330, 230), QStringLiteral("原图文件缺失")));
    }

    const PhotoFeatures features = photo.features();
    const QString dimensions =
        photo.dimensions().isValid() && !photo.dimensions().isEmpty()
        ? QStringLiteral("%1 × %2")
              .arg(photo.dimensions().width())
              .arg(photo.dimensions().height())
        : QStringLiteral("未知");
    const QString dateText = photo.capturedAt().isValid()
        ? photo.capturedAt().toString(QStringLiteral("yyyy-MM-dd HH:mm"))
        : QStringLiteral("未知");
    const bool fileAvailable = photo.isFileAvailable();
    const QString hueText = features.dominantHue < 0
        ? QStringLiteral("无")
        : QStringLiteral("%1°").arg(features.dominantHue);
    m_infoValueLabels.value(QStringLiteral("size"))
        ->setText(formattedFileSize(photo.fileSize()));
    m_infoValueLabels.value(QStringLiteral("dimensions"))->setText(dimensions);
    m_infoValueLabels.value(QStringLiteral("date"))->setText(dateText);
    m_infoValueLabels.value(QStringLiteral("dateSource"))
        ->setText(photo.dateSource().isEmpty()
                      ? QStringLiteral("未知")
                      : photo.dateSource());
    m_infoValueLabels.value(QStringLiteral("brightness"))
        ->setText(QStringLiteral("%1 / 255")
                      .arg(features.brightness, 0, 'f', 0));
    m_infoValueLabels.value(QStringLiteral("distribution"))
        ->setText(QStringLiteral("暗 %1%  中 %2%  亮 %3%")
                      .arg(features.shadowRatio * 100.0, 0, 'f', 0)
                      .arg(features.midRatio * 100.0, 0, 'f', 0)
                      .arg(features.highRatio * 100.0, 0, 'f', 0));
    m_infoValueLabels.value(QStringLiteral("tone"))
        ->setText(photoBrightnessCategory(photo));
    m_infoValueLabels.value(QStringLiteral("color"))
        ->setText(photoColorCategory(photo));
    m_infoValueLabels.value(QStringLiteral("hue"))->setText(hueText);
    QLabel *fileStateLabel =
        m_infoValueLabels.value(QStringLiteral("fileState"));
    fileStateLabel->setText(
        fileAvailable ? QStringLiteral("文件存在") : QStringLiteral("文件缺失"));
    fileStateLabel->setStyleSheet(
        fileAvailable
            ? QStringLiteral("color: #89dfc9;")
            : QStringLiteral("color: #ff9a88;"));
}

void MainWindow::updateActionState()
{
    const bool busy = m_importWatcher->isRunning();
    const bool hasLibrary = !m_activeLibraryId.isEmpty();
    const bool hasPhoto = !m_currentPhotoId.isEmpty();

    // 动作状态由“是否正在导入、是否有库、是否有照片”共同决定，菜单和工具栏同步更新。
    m_newLibraryAction->setEnabled(!busy);
    m_importAction->setEnabled(!busy);
    m_openAction->setEnabled(hasPhoto && !busy);
    m_removeAction->setEnabled(hasPhoto && hasLibrary && !busy);
    m_renameLibraryAction->setEnabled(hasLibrary && !busy);
    m_deleteLibraryAction->setEnabled(hasLibrary && !busy);
    m_brightnessAction->setEnabled(hasLibrary);
    m_colorAction->setEnabled(hasLibrary);
    m_dateAction->setEnabled(hasLibrary);
    m_galleryAction->setEnabled(!m_visiblePhotos.isEmpty());
    m_tableAction->setEnabled(!m_visiblePhotos.isEmpty());
    m_newLibraryButton->setEnabled(!busy);
}

void MainWindow::saveCatalog()
{
    QString error;
    if (!m_repository.save(m_catalog, &error)) {
        m_storageLabel->setText(QStringLiteral("保存失败"));
        QMessageBox::critical(this, QStringLiteral("无法保存画册"), error);
        return;
    }
    // 状态栏只显示简短结果，完整文件地址仍保存在 tooltip 中供排查。
    m_storageLabel->setText(QStringLiteral("数据已保存"));
}

void MainWindow::selectClassifier(const QString &classifierId)
{
    if (classifierId.isEmpty() || !classifierById(classifierId)) {
        return;
    }

    const int comboIndex = m_classifierCombo->findData(classifierId);
    if (comboIndex >= 0 && comboIndex != m_classifierCombo->currentIndex()) {
        const QSignalBlocker blocker(m_classifierCombo);
        m_classifierCombo->setCurrentIndex(comboIndex);
    }

    // 分类来源只改变“如何组织当前库”，不会移动原文件，也不会重写照片资产。
    m_activeClassifierId = classifierId;
    const QList<QAction *> actions{
        m_brightnessAction, m_colorAction, m_dateAction};
    for (QAction *action : actions) {
        action->setChecked(action->data().toString() == classifierId);
    }

    m_selectedCategoryName.clear();
    m_categoryPhotoIds.clear();
    m_showAllCategory = true;
    rebuildCategoryTree();
    refreshViews();
}

void MainWindow::sortPhotos(QList<Photo> &photos) const
{
    // std::stable_sort 保证主键相同的照片仍有稳定顺序；名称比较使用系统本地化规则。
    std::stable_sort(
        photos.begin(),
        photos.end(),
        [this](const Photo &first, const Photo &second) {
            if (m_sortKey == QStringLiteral("size")) {
                if (first.fileSize() != second.fileSize()) {
                    return first.fileSize() > second.fileSize();
                }
            } else if (m_sortKey == QStringLiteral("date")) {
                const bool firstValid = first.capturedAt().isValid();
                const bool secondValid = second.capturedAt().isValid();
                if (firstValid != secondValid) {
                    return firstValid;
                }
                if (firstValid && first.capturedAt() != second.capturedAt()) {
                    return first.capturedAt() > second.capturedAt();
                }
            } else if (m_sortKey == QStringLiteral("brightness")) {
                if (first.features().brightness != second.features().brightness) {
                    return first.features().brightness
                        > second.features().brightness;
                }
            } else if (m_sortKey == QStringLiteral("color")) {
                // 没有色相的灰度照片放到最后，不让 -1 排到暖色之前。
                int firstHue = first.features().dominantHue;
                int secondHue = second.features().dominantHue;
                if (firstHue < 0) {
                    firstHue = 360;
                }
                if (secondHue < 0) {
                    secondHue = 360;
                }
                if (firstHue != secondHue) {
                    return firstHue < secondHue;
                }
            }
            return first.fileName().localeAwareCompare(second.fileName()) < 0;
        });
}

QStringList MainWindow::selectedPhotoIds() const
{
    QSet<QString> uniqueIds;
    if (m_viewStack->currentIndex() == 0) {
        const QModelIndexList indexes = m_galleryView->selectionModel()->selectedIndexes();
        for (const QModelIndex &index : indexes) {
            const QString id =
                index.data(PhotoGalleryModel::PhotoIdRole).toString();
            if (!id.isEmpty()) {
                uniqueIds.insert(id);
            }
        }
    } else {
        const QModelIndexList rows =
            m_tableView->selectionModel()->selectedRows(0);
        for (const QModelIndex &index : rows) {
            const QString id = index.data(Qt::UserRole).toString();
            if (!id.isEmpty()) {
                uniqueIds.insert(id);
            }
        }
    }

    if (uniqueIds.isEmpty() && !m_currentPhotoId.isEmpty()) {
        uniqueIds.insert(m_currentPhotoId);
    }
    return uniqueIds.values();
}

QString MainWindow::classifyLabel() const
{
    const ClassificationStrategy *strategy =
        classifierById(m_activeClassifierId);
    return strategy ? strategy->displayName() : QStringLiteral("影调");
}

const ClassificationStrategy *MainWindow::classifierById(
    const QString &classifierId) const
{
    // “下拉框字符串 → 既有策略对象”的映射。新增分类器时同时增加 combo 项
    // 和这里的分支即可；也可进一步改为 QHash 注册表。
    if (classifierId == QStringLiteral("brightness")) {
        return &m_brightnessClassifier;
    }
    if (classifierId == QStringLiteral("color")) {
        return &m_colorClassifier;
    }
    if (classifierId == QStringLiteral("date")) {
        return &m_dateClassifier;
    }
    return nullptr;
}
