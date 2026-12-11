// Qt 6 Task Manager for Windows  -  modern UI edition
//  * Dark / Light themes (toggle in the top-right corner)
//  * Summary cards: CPU, Memory, Processes
//  * Process table with avatars, usage bars and status pills
//  * Search, terminate, suspend, resume

#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>

#include <QAction>
#include <QApplication>
#include <QElapsedTimer>
#include <QFrame>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPair>
#include <QPixmap>
#include <QProgressBar>
#include <QPushButton>
#include <QSet>
#include <QSortFilterProxyModel>
#include <QStandardItemModel>
#include <QStyle>
#include <QStyledItemDelegate>
#include <QTableView>
#include <QThread>
#include <QTimer>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <vector>

constexpr int SortRole = Qt::UserRole + 1;
constexpr int PidRole = Qt::UserRole + 2;

// ===========================================================================
// Theme
// ===========================================================================
struct Theme {
    bool dark = true;
    QColor bg, surface, surface2, border, text, muted, accent, ok, warn, danger, selection;
};

static Theme makeTheme(bool dark)
{
    Theme t;
    t.dark = dark;
    if (dark) {
        t.bg = QColor("#0e1117");
        t.surface = QColor("#161b24");
        t.surface2 = QColor("#1f2633");
        t.border = QColor("#2a3242");
        t.text = QColor("#e8ebf2");
        t.muted = QColor("#8a93a8");
        t.accent = QColor("#6c8dff");
        t.ok = QColor("#34d399");
        t.warn = QColor("#fbbf24");
        t.danger = QColor("#f87171");
        t.selection = QColor(108, 141, 255, 50);
    } else {
        t.bg = QColor("#f3f5fa");
        t.surface = QColor("#ffffff");
        t.surface2 = QColor("#e9edf5");
        t.border = QColor("#dfe4ee");
        t.text = QColor("#1a2030");
        t.muted = QColor("#6b7488");
        t.accent = QColor("#4a6cf7");
        t.ok = QColor("#16a34a");
        t.warn = QColor("#d97706");
        t.danger = QColor("#dc2626");
        t.selection = QColor(74, 108, 247, 38);
    }
    return t;
}

static QString rgba(const QColor& c, int a = 255)
{
    return QStringLiteral("rgba(%1,%2,%3,%4)").arg(c.red()).arg(c.green()).arg(c.blue()).arg(a);
}

static QString buildStyleSheet(const Theme& t)
{
    QString qss = QStringLiteral(R"QSS(
QWidget { color: %text%; font-family: "Segoe UI", sans-serif; font-size: 10pt; }
QMainWindow, QWidget#root { background: %bg%; }
QDialog, QMessageBox { background: %surface%; }
QLabel { background: transparent; }

QToolTip { background: %surface2%; color: %text%; border: 1px solid %border%; padding: 6px 8px; }

QLabel#title { font-size: 21pt; font-weight: 700; }
QLabel#subtitle { color: %muted%; }
QLabel#badge, QLabel#badgeAdmin { border-radius: 10px; padding: 3px 10px; font-weight: 600; font-size: 9pt; }
QLabel#badge { background: %accentA%; color: %accent%; }
QLabel#badgeAdmin { background: %okA%; color: %ok%; }
QLabel#footer { color: %muted%; font-size: 9pt; }

QFrame#card { background: %surface%; border: 1px solid %border%; border-radius: 14px; }
QLabel#cardTitle { color: %muted%; font-size: 9pt; font-weight: 600; }
QLabel#cardValue { font-size: 24pt; font-weight: 700; }
QLabel#cardSub { color: %muted%; font-size: 9pt; }

QProgressBar { background: %surface2%; border: none; border-radius: 3px; min-height: 6px; max-height: 6px; }
QProgressBar::chunk { background: %accent%; border-radius: 3px; }
QProgressBar[level="mid"]::chunk { background: %warn%; }
QProgressBar[level="high"]::chunk { background: %danger%; }

QLineEdit#search { background: %surface%; border: 1px solid %border%; border-radius: 10px; padding: 9px 12px; selection-background-color: %accent%; }
QLineEdit#search:focus { border: 1px solid %accent%; }

QPushButton { background: %surface%; border: 1px solid %border%; border-radius: 10px; padding: 9px 16px; font-weight: 600; }
QPushButton:hover { background: %surface2%; }
QPushButton:pressed { background: %border%; }
QPushButton:disabled { color: %muted%; background: transparent; border: 1px solid %border%; }
QPushButton#ghost { background: transparent; }
QPushButton#ghost:hover { background: %surface2%; }
QPushButton#toggle:checked { background: %accentA%; color: %accent%; border: 1px solid %accentB%; }
QPushButton#danger { background: %dangerA%; color: %danger%; border: 1px solid %dangerB%; }
QPushButton#danger:hover { background: %dangerB%; }
QPushButton#warn { background: %warnA%; color: %warn%; border: 1px solid %warnB%; }
QPushButton#warn:hover { background: %warnB%; }
QPushButton#ok { background: %okA%; color: %ok%; border: 1px solid %okB%; }
QPushButton#ok:hover { background: %okB%; }
QPushButton#danger:disabled, QPushButton#warn:disabled, QPushButton#ok:disabled { background: transparent; color: %muted%; border: 1px solid %border%; }

QTableView { background: %surface%; border: 1px solid %border%; border-radius: 12px; padding: 4px; outline: 0; gridline-color: transparent; }
QTableView::item { border: none; padding: 0px; }
QHeaderView { background: %surface%; }
QHeaderView::section { background: %surface%; color: %muted%; border: none; border-bottom: 1px solid %border%; padding: 10px 14px; font-weight: 600; }
QTableCornerButton::section { background: %surface%; border: none; }

QScrollBar:vertical { background: transparent; width: 12px; margin: 4px 2px 4px 0px; }
QScrollBar::handle:vertical { background: %border%; border-radius: 4px; min-height: 30px; margin: 0px 2px; }
QScrollBar::handle:vertical:hover { background: %muted%; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0px; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }
QScrollBar:horizontal { background: transparent; height: 12px; margin: 0px 4px 2px 4px; }
QScrollBar::handle:horizontal { background: %border%; border-radius: 4px; min-width: 30px; margin: 2px 0px; }
QScrollBar::handle:horizontal:hover { background: %muted%; }
QScrollBar::add-line:horizontal, QScrollBar::sub-line:horizontal { width: 0px; }
QScrollBar::add-page:horizontal, QScrollBar::sub-page:horizontal { background: none; }

QMenu { background: %surface%; border: 1px solid %border%; border-radius: 8px; padding: 6px; }
QMenu::item { padding: 8px 24px; border-radius: 6px; }
QMenu::item:selected { background: %accentA%; color: %text%; }
QMenu::item:disabled { color: %muted%; }
)QSS");

    const QList<QPair<QString, QString>> tokens = {
        { "%bg%", rgba(t.bg) },
        { "%surface2%", rgba(t.surface2) },
        { "%surface%", rgba(t.surface) },
        { "%border%", rgba(t.border) },
        { "%text%", rgba(t.text) },
        { "%muted%", rgba(t.muted) },
        { "%accentA%", rgba(t.accent, 40) },
        { "%accentB%", rgba(t.accent, 110) },
        { "%accent%", rgba(t.accent) },
        { "%okA%", rgba(t.ok, 38) },
        { "%okB%", rgba(t.ok, 90) },
        { "%ok%", rgba(t.ok) },
        { "%warnA%", rgba(t.warn, 38) },
        { "%warnB%", rgba(t.warn, 90) },
        { "%warn%", rgba(t.warn) },
        { "%dangerA%", rgba(t.danger, 38) },
        { "%dangerB%", rgba(t.danger, 90) },
        { "%danger%", rgba(t.danger) },
    };
    for (const auto& kv : tokens) qss.replace(kv.first, kv.second);
    return qss;
}

static QIcon searchIcon(const QColor& c)
{
    QPixmap pm(32, 32);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    p.setPen(QPen(c, 3, Qt::SolidLine, Qt::RoundCap));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(QRectF(5, 5, 14, 14));
    p.drawLine(QPointF(18, 18), QPointF(26, 26));
    p.end();
    return QIcon(pm);
}

// ===========================================================================
// Native structures (NtQuerySystemInformation -> SystemProcessInformation)
// ===========================================================================
struct NtUnicodeString {
    USHORT Length;
    USHORT MaximumLength;
    PWSTR Buffer;
};

struct NtThread {
    LARGE_INTEGER KernelTime;
    LARGE_INTEGER UserTime;
    LARGE_INTEGER CreateTime;
    ULONG WaitTime;
    PVOID StartAddress;
    HANDLE UniqueProcess;
    HANDLE UniqueThread;
    LONG Priority;
    LONG BasePriority;
    ULONG ContextSwitches;
    ULONG ThreadState;  // 5 = Waiting
    ULONG WaitReason;   // 5 = Suspended
};

struct NtProc {
    ULONG NextEntryOffset;
    ULONG NumberOfThreads;
    LARGE_INTEGER WorkingSetPrivateSize;
    ULONG HardFaultCount;
    ULONG NumberOfThreadsHighWatermark;
    ULONGLONG CycleTime;
    LARGE_INTEGER CreateTime;
    LARGE_INTEGER UserTime;
    LARGE_INTEGER KernelTime;
    NtUnicodeString ImageName;
    LONG BasePriority;
    HANDLE UniqueProcessId;
    HANDLE InheritedFromUniqueProcessId;
    ULONG HandleCount;
    ULONG SessionId;
    ULONG_PTR UniqueProcessKey;
    SIZE_T PeakVirtualSize;
    SIZE_T VirtualSize;
    ULONG PageFaultCount;
    SIZE_T PeakWorkingSetSize;
    SIZE_T WorkingSetSize;
    SIZE_T QuotaPeakPagedPoolUsage;
    SIZE_T QuotaPagedPoolUsage;
    SIZE_T QuotaPeakNonPagedPoolUsage;
    SIZE_T QuotaNonPagedPoolUsage;
    SIZE_T PagefileUsage;
    SIZE_T PeakPagefileUsage;
    SIZE_T PrivatePageCount;
    LARGE_INTEGER ReadOperationCount;
    LARGE_INTEGER WriteOperationCount;
    LARGE_INTEGER OtherOperationCount;
    LARGE_INTEGER ReadTransferCount;
    LARGE_INTEGER WriteTransferCount;
    LARGE_INTEGER OtherTransferCount;
    NtThread Threads[1];
};

typedef LONG (NTAPI *NtQuerySystemInformationFn)(ULONG, PVOID, ULONG, PULONG);
typedef LONG (NTAPI *NtProcessFn)(HANDLE);

static NtQuerySystemInformationFn pNtQuerySystemInformation = nullptr;
static NtProcessFn pNtSuspendProcess = nullptr;
static NtProcessFn pNtResumeProcess = nullptr;

static void loadNtFunctions()
{
    HMODULE nt = GetModuleHandleW(L"ntdll.dll");
    if (!nt) return;
    pNtQuerySystemInformation =
        reinterpret_cast<NtQuerySystemInformationFn>(GetProcAddress(nt, "NtQuerySystemInformation"));
    pNtSuspendProcess = reinterpret_cast<NtProcessFn>(GetProcAddress(nt, "NtSuspendProcess"));
    pNtResumeProcess = reinterpret_cast<NtProcessFn>(GetProcAddress(nt, "NtResumeProcess"));
}

static QString winErrorText(DWORD code)
{
    wchar_t* buf = nullptr;
    DWORD len = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, 0, reinterpret_cast<LPWSTR>(&buf), 0, nullptr);
    QString text = len ? QString::fromWCharArray(buf, static_cast<int>(len)).trimmed()
                       : QStringLiteral("Error %1").arg(code);
    if (buf) LocalFree(buf);
    return text;
}

static bool isAdmin() { return IsUserAnAdmin() != FALSE; }

static QString fmtMem(quint64 bytes)
{
    const double mb = bytes / 1048576.0;
    return mb >= 1024.0 ? QString::number(mb / 1024.0, 'f', 2) + QStringLiteral(" GB")
                        : QString::number(mb, 'f', 1) + QStringLiteral(" MB");
}

// ===========================================================================
// Data types
// ===========================================================================
struct RawProc {
    quint32 pid;
    QString name;
    double cpu;      // percent of total CPU capacity
    quint64 mem;     // working set, bytes
    quint32 threads;
    bool suspended;
};

struct SelectedProc {
    quint32 pid;
    QString name;
};

// ===========================================================================
// Proxy model: sort + search (name or PID)
// ===========================================================================
class ProcFilter : public QSortFilterProxyModel {
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

    void setQuery(const QString& q)
    {
        m_query = q.trimmed();
        invalidateFilter();
    }

protected:
    bool filterAcceptsRow(int row, const QModelIndex& parent) const override
    {
        if (m_query.isEmpty()) return true;
        QAbstractItemModel* src = sourceModel();
        const QString name = src->index(row, 0, parent).data().toString();
        const QString pid = src->index(row, 1, parent).data().toString();
        return name.contains(m_query, Qt::CaseInsensitive) || pid.contains(m_query);
    }

private:
    QString m_query;
};

// ===========================================================================
// Delegate: avatars, usage bars, status pills
// ===========================================================================
class ProcDelegate : public QStyledItemDelegate {
public:
    explicit ProcDelegate(const Theme* theme, QObject* parent = nullptr)
        : QStyledItemDelegate(parent), m_t(theme) {}

    void setMaxMem(double bytes) { m_maxMem = std::max(1.0, bytes); }

    QSize sizeHint(const QStyleOptionViewItem&, const QModelIndex&) const override
    {
        return QSize(100, 46);
    }

    void paint(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx) const override
    {
        const Theme& t = *m_t;
        const QRect r = opt.rect;
        const bool susp = idx.siblingAtColumn(5).data(SortRole).toInt() == 1;
        const QColor textCol = susp ? t.muted : t.text;

        p->save();
        p->setRenderHint(QPainter::Antialiasing);

        if (opt.state & QStyle::State_Selected) p->fillRect(r, t.selection);

        // thin row separator
        QColor sep = t.border;
        sep.setAlpha(110);
        p->setPen(sep);
        p->drawLine(r.bottomLeft(), r.bottomRight());

        switch (idx.column()) {
        case 0: paintName(p, opt, idx, r, textCol); break;
        case 2:
        case 3: paintBar(p, opt, idx, r, textCol); break;
        case 5: paintPill(p, opt, idx, r, susp); break;
        default: {
            Qt::Alignment al = Qt::Alignment(idx.data(Qt::TextAlignmentRole).toInt());
            if (!(al & (Qt::AlignHorizontal_Mask))) al |= Qt::AlignLeft;
            al |= Qt::AlignVCenter;
            p->setPen(t.muted);
            p->setFont(opt.font);
            p->drawText(r.adjusted(14, 0, -14, 0), int(al), idx.data().toString());
        } break;
        }
        p->restore();
    }

private:
    void paintName(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx,
                   const QRect& r, const QColor& textCol) const
    {
        const Theme& t = *m_t;
        const QString name = idx.data().toString();

        const QRect av(r.left() + 14, r.center().y() - 14, 28, 28);
        const int hue = int(qHash(name.toLower()) % 360);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor::fromHsl(hue, t.dark ? 130 : 150, t.dark ? 95 : 140));
        p->drawRoundedRect(av, 8, 8);

        QFont lf = opt.font;
        lf.setBold(true);
        p->setFont(lf);
        p->setPen(Qt::white);
        p->drawText(av, Qt::AlignCenter, name.left(1).toUpper());

        QFont nf = opt.font;
        nf.setWeight(QFont::DemiBold);
        p->setFont(nf);
        p->setPen(textCol);
        const int x = av.right() + 12;
        const int w = std::max(10, r.right() - x - 10);
        p->drawText(QRect(x, r.top(), w, r.height()), Qt::AlignVCenter | Qt::AlignLeft,
                    QFontMetrics(nf).elidedText(name, Qt::ElideRight, w));
    }

    void paintBar(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx,
                  const QRect& r, const QColor& textCol) const
    {
        const Theme& t = *m_t;
        const double val = idx.data(SortRole).toDouble();
        double frac;
        QColor barCol;
        if (idx.column() == 2) {
            frac = std::sqrt(std::clamp(val / 100.0, 0.0, 1.0));
            barCol = val < 25 ? t.ok : (val < 60 ? t.warn : t.danger);
        } else {
            frac = std::sqrt(std::clamp(val / m_maxMem, 0.0, 1.0));
            barCol = t.accent;
        }

        const int textW = 74;
        const QRect textRect(r.right() - 14 - textW, r.top(), textW, r.height());
        const QRect track(r.left() + 14, r.center().y() - 3,
                          std::max(10, r.width() - 28 - textW - 10), 6);

        p->setPen(Qt::NoPen);
        p->setBrush(t.surface2);
        p->drawRoundedRect(track, 3, 3);
        if (val > 0.0) {
            QRect fill = track;
            fill.setWidth(std::max(6, int(track.width() * frac)));
            p->setBrush(barCol);
            p->drawRoundedRect(fill, 3, 3);
        }

        p->setFont(opt.font);
        p->setPen(textCol);
        p->drawText(textRect, Qt::AlignRight | Qt::AlignVCenter, idx.data().toString());
    }

    void paintPill(QPainter* p, const QStyleOptionViewItem& opt, const QModelIndex& idx,
                   const QRect& r, bool susp) const
    {
        const Theme& t = *m_t;
        const QString txt = idx.data().toString();

        QFont f = opt.font;
        f.setPointSizeF(std::max(8.0, f.pointSizeF() * 0.9));
        f.setBold(true);
        p->setFont(f);

        const int w = QFontMetrics(f).horizontalAdvance(txt) + 34;
        const QRect pill(r.left() + 14, r.center().y() - 12, w, 24);
        const QColor col = susp ? t.warn : t.ok;
        QColor fill = col;
        fill.setAlpha(40);

        p->setPen(Qt::NoPen);
        p->setBrush(fill);
        p->drawRoundedRect(pill, 12, 12);
        p->setBrush(col);
        p->drawEllipse(QPointF(pill.left() + 13, pill.center().y()), 3.0, 3.0);
        p->setPen(col);
        p->drawText(pill.adjusted(24, 0, -8, 0), Qt::AlignVCenter | Qt::AlignLeft, txt);
    }

    const Theme* m_t;
    double m_maxMem = 1.0;
};

// ===========================================================================
// Main window
// ===========================================================================
class MainWindow : public QMainWindow {
public:
    MainWindow()
    {
        loadNtFunctions();
        m_cores = std::max(1, QThread::idealThreadCount());
        m_clock.start();

        setWindowTitle(QStringLiteral("Task Manager"));
        resize(1180, 780);
        setMinimumSize(960, 620);

        auto* root = new QWidget(this);
        root->setObjectName("root");
        setCentralWidget(root);
        auto* page = new QVBoxLayout(root);
        page->setContentsMargins(28, 22, 28, 18);
        page->setSpacing(18);

        // ---------- header ----------
        auto* titleBox = new QVBoxLayout;
        titleBox->setSpacing(2);
        auto* title = new QLabel(tr("Task Manager"));
        title->setObjectName("title");
        auto* subRow = new QHBoxLayout;
        subRow->setSpacing(10);
        auto* subtitle = new QLabel(tr("Monitor and control your running processes"));
        subtitle->setObjectName("subtitle");
        auto* badge = new QLabel(isAdmin() ? tr("Administrator") : tr("Standard user"));
        badge->setObjectName(isAdmin() ? "badgeAdmin" : "badge");
        subRow->addWidget(subtitle);
        subRow->addWidget(badge);
        subRow->addStretch();
        titleBox->addWidget(title);
        titleBox->addLayout(subRow);

        m_btnTheme = new QPushButton;
        m_btnTheme->setObjectName("ghost");
        m_btnTheme->setCursor(Qt::PointingHandCursor);

        auto* header = new QHBoxLayout;
        header->addLayout(titleBox, 1);
        header->addWidget(m_btnTheme, 0, Qt::AlignTop);
        page->addLayout(header);

        // ---------- summary cards ----------
        m_cardCpu = makeCard(tr("CPU usage"), true);
        m_cardMem = makeCard(tr("Memory"), true);
        m_cardProc = makeCard(tr("Processes"), false);
        auto* cards = new QHBoxLayout;
        cards->setSpacing(16);
        cards->addWidget(m_cardCpu.frame, 1);
        cards->addWidget(m_cardMem.frame, 1);
        cards->addWidget(m_cardProc.frame, 1);
        page->addLayout(cards);

        // ---------- toolbar ----------
        m_search = new QLineEdit;
        m_search->setObjectName("search");
        m_search->setPlaceholderText(tr("Search by name or PID   (Ctrl+F)"));
        m_search->setClearButtonEnabled(true);
        m_search->setMinimumWidth(300);
        m_search->setMaximumWidth(440);
        m_searchAction = m_search->addAction(searchIcon(QColor("#888888")), QLineEdit::LeadingPosition);

        m_btnLive = new QPushButton(tr("●  Live"));
        m_btnLive->setObjectName("toggle");
        m_btnLive->setCheckable(true);
        m_btnLive->setChecked(true);
        m_btnLive->setToolTip(tr("Auto-refresh every 2 seconds"));
        m_btnRefresh = new QPushButton(tr("⟳  Refresh"));
        m_btnSuspend = new QPushButton(tr("❚❚  Suspend"));
        m_btnSuspend->setObjectName("warn");
        m_btnResume = new QPushButton(tr("▶  Resume"));
        m_btnResume->setObjectName("ok");
        m_btnKill = new QPushButton(tr("✕  Terminate"));
        m_btnKill->setObjectName("danger");
        for (auto* b : { m_btnLive, m_btnRefresh, m_btnSuspend, m_btnResume, m_btnKill, m_btnTheme })
            b->setCursor(Qt::PointingHandCursor);

        auto* toolbar = new QHBoxLayout;
        toolbar->setSpacing(10);
        toolbar->addWidget(m_search);
        toolbar->addStretch();
        toolbar->addWidget(m_btnLive);
        toolbar->addWidget(m_btnRefresh);
        toolbar->addSpacing(8);
        toolbar->addWidget(m_btnSuspend);
        toolbar->addWidget(m_btnResume);
        toolbar->addWidget(m_btnKill);
        if (!isAdmin()) {
            auto* btnAdmin = new QPushButton(tr("Run as admin"));
            btnAdmin->setCursor(Qt::PointingHandCursor);
            btnAdmin->setToolTip(tr("Restart with administrator rights to manage protected processes"));
            toolbar->addWidget(btnAdmin);
            connect(btnAdmin, &QPushButton::clicked, this, [this] { restartAsAdmin(); });
        }
        page->addLayout(toolbar);

        // ---------- table ----------
        m_model.setHorizontalHeaderLabels(m_headerBase);
        for (int c = 1; c <= 4; ++c)
            m_model.setHeaderData(c, Qt::Horizontal, int(Qt::AlignRight | Qt::AlignVCenter),
                                  Qt::TextAlignmentRole);

        m_proxy = new ProcFilter(this);
        m_proxy->setSourceModel(&m_model);
        m_proxy->setSortRole(SortRole);
        m_proxy->setSortCaseSensitivity(Qt::CaseInsensitive);
        m_proxy->setDynamicSortFilter(false);  // re-sorted once per refresh (faster)

        m_delegate = new ProcDelegate(&m_theme, this);

        m_view = new QTableView;
        m_view->setModel(m_proxy);
        m_view->setItemDelegate(m_delegate);
        m_view->setSelectionBehavior(QAbstractItemView::SelectRows);
        m_view->setSelectionMode(QAbstractItemView::ExtendedSelection);
        m_view->setEditTriggers(QAbstractItemView::NoEditTriggers);
        m_view->setShowGrid(false);
        m_view->setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
        m_view->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
        m_view->setSortingEnabled(true);
        m_view->verticalHeader()->setVisible(false);
        m_view->verticalHeader()->setDefaultSectionSize(46);
        auto* hh = m_view->horizontalHeader();
        hh->setHighlightSections(false);
        hh->setStretchLastSection(false);
        hh->setSectionResizeMode(0, QHeaderView::Stretch);
        const int widths[] = { 0, 90, 210, 210, 100, 150 };
        for (int c = 1; c < 6; ++c) {
            hh->setSectionResizeMode(c, QHeaderView::Fixed);
            m_view->setColumnWidth(c, widths[c]);
        }
        m_view->setContextMenuPolicy(Qt::CustomContextMenu);
        page->addWidget(m_view, 1);

        m_footer = new QLabel;
        m_footer->setObjectName("footer");
        page->addWidget(m_footer);

        // ---------- actions ----------
        m_actKill = new QAction(tr("Terminate"), this);
        m_actKill->setShortcut(QKeySequence::Delete);
        m_actKill->setShortcutContext(Qt::WidgetShortcut);  // only when the table has focus
        m_view->addAction(m_actKill);
        m_actSuspend = new QAction(tr("Suspend"), this);
        m_actResume = new QAction(tr("Resume"), this);

        auto* actRefresh = new QAction(tr("Refresh"), this);
        actRefresh->setShortcut(Qt::Key_F5);
        addAction(actRefresh);
        auto* actFind = new QAction(tr("Find"), this);
        actFind->setShortcut(QKeySequence::Find);
        addAction(actFind);

        // ---------- connections ----------
        connect(m_search, &QLineEdit::textChanged, this, [this](const QString& text) {
            m_proxy->setQuery(text);
            updateSelectionState();
        });
        connect(m_actKill, &QAction::triggered, this, [this] { terminateSelected(); });
        connect(m_actSuspend, &QAction::triggered, this, [this] { suspendSelected(true); });
        connect(m_actResume, &QAction::triggered, this, [this] { suspendSelected(false); });
        connect(m_btnKill, &QPushButton::clicked, m_actKill, &QAction::trigger);
        connect(m_btnSuspend, &QPushButton::clicked, m_actSuspend, &QAction::trigger);
        connect(m_btnResume, &QPushButton::clicked, m_actResume, &QAction::trigger);
        connect(m_btnRefresh, &QPushButton::clicked, this, [this] { refresh(); });
        connect(actRefresh, &QAction::triggered, this, [this] { refresh(); });
        connect(actFind, &QAction::triggered, this, [this] {
            m_search->setFocus();
            m_search->selectAll();
        });
        connect(m_btnLive, &QPushButton::toggled, this, [this](bool on) {
            if (on) m_timer.start(); else m_timer.stop();
        });
        connect(m_btnTheme, &QPushButton::clicked, this, [this] { applyTheme(!m_theme.dark); });
        connect(&m_timer, &QTimer::timeout, this, [this] { refresh(); });
        connect(hh, &QHeaderView::sortIndicatorChanged, this, [this] { updateHeaderArrows(); });
        connect(m_view->selectionModel(), &QItemSelectionModel::selectionChanged, this,
                [this] { updateSelectionState(); });
        connect(m_view, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
            QMenu menu(this);
            menu.addAction(m_actSuspend);
            menu.addAction(m_actResume);
            menu.addSeparator();
            menu.addAction(m_actKill);
            menu.exec(m_view->viewport()->mapToGlobal(pos));
        });

        applyTheme(true);
        m_view->sortByColumn(3, Qt::DescendingOrder);
        updateHeaderArrows();
        updateSelectionState();

        m_timer.setInterval(2000);
        refresh();
        m_timer.start();
    }

private:
    // ----- UI helpers ------------------------------------------------------
    struct Card {
        QFrame* frame = nullptr;
        QLabel* value = nullptr;
        QLabel* sub = nullptr;
        QProgressBar* bar = nullptr;
    };

    Card makeCard(const QString& titleText, bool withBar)
    {
        Card c;
        c.frame = new QFrame;
        c.frame->setObjectName("card");
        auto* v = new QVBoxLayout(c.frame);
        v->setContentsMargins(20, 16, 20, 18);
        v->setSpacing(4);

        auto* t = new QLabel(titleText.toUpper());
        t->setObjectName("cardTitle");
        c.value = new QLabel(QStringLiteral("—"));
        c.value->setObjectName("cardValue");
        c.sub = new QLabel;
        c.sub->setObjectName("cardSub");

        v->addWidget(t);
        v->addWidget(c.value);
        v->addWidget(c.sub);
        if (withBar) {
            c.bar = new QProgressBar;
            c.bar->setTextVisible(false);
            c.bar->setRange(0, 1000);
            v->addSpacing(6);
            v->addWidget(c.bar);
        }
        v->addStretch(1);
        return c;
    }

    static void setLevel(QProgressBar* b, double pct)
    {
        const char* lv = pct >= 85 ? "high" : (pct >= 60 ? "mid" : "low");
        if (b->property("level").toString() != QString::fromLatin1(lv)) {
            b->setProperty("level", QString::fromLatin1(lv));
            b->style()->unpolish(b);
            b->style()->polish(b);
        }
    }

    void applyTheme(bool dark)
    {
        m_theme = makeTheme(dark);
        qApp->setStyleSheet(buildStyleSheet(m_theme));
        m_btnTheme->setText(dark ? tr("☀  Light mode") : tr("☾  Dark mode"));
        m_searchAction->setIcon(searchIcon(m_theme.muted));
        m_view->viewport()->update();
    }

    void updateHeaderArrows()
    {
        auto* hh = m_view->horizontalHeader();
        const int sc = hh->sortIndicatorSection();
        const bool asc = hh->sortIndicatorOrder() == Qt::AscendingOrder;
        for (int c = 0; c < m_headerBase.size(); ++c) {
            const QString arrow = (c == sc) ? (asc ? QStringLiteral("  ▲") : QStringLiteral("  ▼"))
                                            : QString();
            m_model.setHeaderData(c, Qt::Horizontal, m_headerBase[c] + arrow);
        }
    }

    void updateSelectionState()
    {
        const int sel = m_view->selectionModel()->selectedRows().size();
        const bool has = sel > 0;
        m_btnKill->setEnabled(has);
        m_btnSuspend->setEnabled(has);
        m_btnResume->setEnabled(has);
        m_actKill->setEnabled(has);
        m_actSuspend->setEnabled(has);
        m_actResume->setEnabled(has);
        m_footer->setText(
            tr("Showing %1 of %2 processes   ·   %3 selected   ·   Del = terminate   ·   F5 = refresh   ·   Ctrl+F = search")
                .arg(m_proxy->rowCount())
                .arg(m_model.rowCount())
                .arg(sel));
    }

    // ----- sampling --------------------------------------------------------
    bool sample(std::vector<RawProc>& out)
    {
        if (!pNtQuerySystemInformation) return false;

        QByteArray buf(1 << 20, 0);
        const LONG lengthMismatch = static_cast<LONG>(0xC0000004L);
        LONG status = 0;
        for (int attempt = 0; attempt < 8; ++attempt) {
            ULONG needed = 0;
            status = pNtQuerySystemInformation(5 /*SystemProcessInformation*/, buf.data(),
                                               static_cast<ULONG>(buf.size()), &needed);
            if (status == lengthMismatch)
                buf.resize(static_cast<int>(needed) + (64 << 10));
            else
                break;
        }
        if (status < 0) return false;

        const qint64 nowNs = m_clock.nsecsElapsed();
        const double wall100ns = double(nowNs - m_prevNs) / 100.0;

        QHash<quint32, quint64> newCpu;
        const NtProc* p = reinterpret_cast<const NtProc*>(buf.constData());

        for (;;) {
            const quint32 pid = static_cast<quint32>(reinterpret_cast<quintptr>(p->UniqueProcessId));
            const quint64 cpuTime = static_cast<quint64>(p->UserTime.QuadPart) +
                                    static_cast<quint64>(p->KernelTime.QuadPart);

            RawProc r;
            r.pid = pid;
            if (p->ImageName.Buffer && p->ImageName.Length)
                r.name = QString::fromWCharArray(p->ImageName.Buffer, p->ImageName.Length / 2);
            else
                r.name = pid == 0 ? QStringLiteral("System Idle Process") : QStringLiteral("System");
            r.mem = p->WorkingSetSize;
            r.threads = p->NumberOfThreads;

            r.cpu = 0;
            auto prev = m_prevCpu.constFind(pid);
            if (prev != m_prevCpu.constEnd() && wall100ns > 0 && cpuTime >= prev.value()) {
                r.cpu = double(cpuTime - prev.value()) * 100.0 / (wall100ns * m_cores);
                r.cpu = std::clamp(r.cpu, 0.0, 100.0);
            }
            newCpu.insert(pid, cpuTime);

            // Suspended = every thread is Waiting with reason Suspended.
            bool susp = p->NumberOfThreads > 0 && pid != 0;
            const NtThread* th = p->Threads;
            for (ULONG i = 0; susp && i < p->NumberOfThreads; ++i)
                if (th[i].ThreadState != 5 || th[i].WaitReason != 5) susp = false;
            r.suspended = susp;

            out.push_back(std::move(r));

            if (p->NextEntryOffset == 0) break;
            p = reinterpret_cast<const NtProc*>(reinterpret_cast<const char*>(p) + p->NextEntryOffset);
        }

        m_prevCpu = std::move(newCpu);
        m_prevNs = nowNs;
        return true;
    }

    static quint64 ftToU64(const FILETIME& f)
    {
        return (quint64(f.dwHighDateTime) << 32) | quint64(f.dwLowDateTime);
    }

    double sampleSystemCpu()
    {
        FILETIME idle, kernel, user;
        double pct = 0;
        if (GetSystemTimes(&idle, &kernel, &user)) {
            const quint64 idleT = ftToU64(idle);
            const quint64 totalT = ftToU64(kernel) + ftToU64(user);  // kernel includes idle
            if (m_prevSysTotal != 0 && totalT > m_prevSysTotal) {
                const double dTotal = double(totalT - m_prevSysTotal);
                const double dIdle = double(idleT - m_prevSysIdle);
                pct = std::clamp(100.0 * (dTotal - dIdle) / dTotal, 0.0, 100.0);
            }
            m_prevSysTotal = totalT;
            m_prevSysIdle = idleT;
        }
        return pct;
    }

    // ----- model update ----------------------------------------------------
    void setCell(int row, int col, const QString& text, const QVariant& key, bool rightAlign)
    {
        QStandardItem* it = m_model.item(row, col);
        if (it->text() != text) it->setText(text);
        if (it->data(SortRole) != key) it->setData(key, SortRole);
        if (rightAlign) it->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
    }

    void refresh()
    {
        std::vector<RawProc> rows;
        if (!sample(rows)) {
            m_footer->setText(tr("Failed to read the process list."));
            return;
        }

        QHash<quint32, int> rowOf;
        for (int r = 0; r < m_model.rowCount(); ++r)
            rowOf.insert(m_model.item(r, 0)->data(PidRole).toUInt(), r);

        QSet<quint32> alive;
        double maxMem = 1;
        int suspended = 0;

        for (const RawProc& pr : rows) {
            alive.insert(pr.pid);
            int row;
            auto it = rowOf.constFind(pr.pid);
            if (it == rowOf.constEnd()) {
                QList<QStandardItem*> items;
                for (int c = 0; c < 6; ++c) {
                    auto* item = new QStandardItem;
                    item->setEditable(false);
                    items.append(item);
                }
                m_model.appendRow(items);
                row = m_model.rowCount() - 1;
                m_model.item(row, 0)->setData(pr.pid, PidRole);
            } else {
                row = it.value();
            }

            setCell(row, 0, pr.name, pr.name.toLower(), false);
            setCell(row, 1, QString::number(pr.pid), pr.pid, true);
            setCell(row, 2, QString::number(pr.cpu, 'f', 1) + QStringLiteral(" %"), pr.cpu, true);
            setCell(row, 3, fmtMem(pr.mem), double(pr.mem), true);
            setCell(row, 4, QString::number(pr.threads), pr.threads, true);
            setCell(row, 5, pr.suspended ? tr("Suspended") : tr("Running"), pr.suspended ? 1 : 0,
                    false);

            if (pr.pid != 0) maxMem = std::max(maxMem, double(pr.mem));
            if (pr.suspended) ++suspended;
        }

        // Remove rows of processes that ended (highest row first).
        QList<int> dead;
        for (auto it = rowOf.constBegin(); it != rowOf.constEnd(); ++it)
            if (!alive.contains(it.key())) dead.append(it.value());
        std::sort(dead.begin(), dead.end(), std::greater<int>());
        for (int r : dead) m_model.removeRow(r);

        m_delegate->setMaxMem(maxMem);
        m_proxy->sort(m_proxy->sortColumn(), m_proxy->sortOrder());

        updateSummary(static_cast<int>(rows.size()), suspended);
        updateSelectionState();
        m_view->viewport()->update();
    }

    void updateSummary(int procCount, int suspended)
    {
        // CPU
        const double cpu = sampleSystemCpu();
        m_cardCpu.value->setText(QString::number(cpu, 'f', 1) + QStringLiteral("%"));
        m_cardCpu.sub->setText(tr("%1 logical cores").arg(m_cores));
        m_cardCpu.bar->setValue(int(cpu * 10));
        setLevel(m_cardCpu.bar, cpu);

        // Memory
        MEMORYSTATUSEX ms;
        ms.dwLength = sizeof(ms);
        if (GlobalMemoryStatusEx(&ms)) {
            const double total = double(ms.ullTotalPhys) / 1073741824.0;
            const double used = total - double(ms.ullAvailPhys) / 1073741824.0;
            const int pct = int(ms.dwMemoryLoad);
            m_cardMem.value->setText(QString::number(used, 'f', 1) + QStringLiteral(" GB"));
            m_cardMem.sub->setText(tr("of %1 GB  ·  %2% in use").arg(total, 0, 'f', 1).arg(pct));
            m_cardMem.bar->setValue(pct * 10);
            setLevel(m_cardMem.bar, pct);
        }

        // Processes
        m_cardProc.value->setText(QString::number(procCount));
        m_cardProc.sub->setText(tr("%1 suspended").arg(suspended));
    }

    // ----- actions ---------------------------------------------------------
    std::vector<SelectedProc> selected() const
    {
        std::vector<SelectedProc> out;
        const QModelIndexList sel = m_view->selectionModel()->selectedRows(0);
        for (const QModelIndex& idx : sel) {
            const QModelIndex src = m_proxy->mapToSource(idx);
            QStandardItem* it = m_model.item(src.row(), 0);
            if (it) out.push_back({ it->data(PidRole).toUInt(), it->text() });
        }
        return out;
    }

    bool guardProtected(const std::vector<SelectedProc>& procs, const QString& verb)
    {
        static const QSet<QString> critical = {
            "system idle process", "system", "registry", "memory compression", "smss.exe",
            "csrss.exe", "wininit.exe", "winlogon.exe", "services.exe", "lsass.exe"
        };
        QStringList bad;
        for (const auto& p : procs)
            if (p.pid == 0 || p.pid == 4 || critical.contains(p.name.toLower()))
                bad << QStringLiteral("%1 (PID %2)").arg(p.name).arg(p.pid);
        if (bad.isEmpty()) return true;

        QMessageBox::warning(this, tr("Protected process"),
                             tr("Refusing to %1 critical system process(es):\n\n%2\n\n"
                                "This could crash or freeze Windows.")
                                 .arg(verb, bad.join('\n')));
        return false;
    }

    void reportErrors(const QStringList& errors, const QString& verb)
    {
        if (errors.isEmpty()) return;
        QMessageBox::critical(this, tr("Operation failed"),
                              tr("Could not %1:\n\n%2\n\nTip: protected processes usually require "
                                 "'Run as admin'.")
                                  .arg(verb, errors.join('\n')));
    }

    void terminateSelected()
    {
        const auto procs = selected();
        if (procs.empty()) return;
        if (!guardProtected(procs, tr("terminate"))) return;

        QStringList names;
        for (size_t i = 0; i < procs.size() && i < 10; ++i)
            names << QStringLiteral("%1 (PID %2)").arg(procs[i].name).arg(procs[i].pid);
        QString list = names.join('\n');
        if (procs.size() > 10) list += tr("\n...and %1 more").arg(procs.size() - 10);

        const auto answer = QMessageBox::warning(
            this, tr("Confirm terminate"),
            tr("Terminate %1 process(es)?\n\n%2\n\nUnsaved data in them will be lost.")
                .arg(procs.size())
                .arg(list),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (answer != QMessageBox::Yes) return;

        QStringList errors;
        for (const auto& p : procs) {
            HANDLE h = OpenProcess(PROCESS_TERMINATE, FALSE, p.pid);
            if (!h || !TerminateProcess(h, 1))
                errors << QStringLiteral("%1 (PID %2): %3")
                              .arg(p.name).arg(p.pid).arg(winErrorText(GetLastError()));
            if (h) CloseHandle(h);
        }
        reportErrors(errors, tr("terminate"));
        QTimer::singleShot(200, this, [this] { refresh(); });
    }

    void suspendSelected(bool suspend)
    {
        const auto procs = selected();
        if (procs.empty()) return;
        if (suspend && !guardProtected(procs, tr("suspend"))) return;

        NtProcessFn fn = suspend ? pNtSuspendProcess : pNtResumeProcess;
        if (!fn) {
            QMessageBox::critical(this, tr("Error"), tr("Required Windows API not available."));
            return;
        }

        QStringList errors;
        for (const auto& p : procs) {
            HANDLE h = OpenProcess(PROCESS_SUSPEND_RESUME, FALSE, p.pid);
            if (!h) {
                errors << QStringLiteral("%1 (PID %2): %3")
                              .arg(p.name).arg(p.pid).arg(winErrorText(GetLastError()));
                continue;
            }
            LONG st = fn(h);
            if (st < 0)
                errors << QStringLiteral("%1 (PID %2): NTSTATUS 0x%3")
                              .arg(p.name).arg(p.pid)
                              .arg(QString::number(static_cast<ULONG>(st), 16).toUpper());
            CloseHandle(h);
        }
        reportErrors(errors, suspend ? tr("suspend") : tr("resume"));
        QTimer::singleShot(150, this, [this] { refresh(); });
    }

    void restartAsAdmin()
    {
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        HINSTANCE r = ShellExecuteW(nullptr, L"runas", path, nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<INT_PTR>(r) > 32) QApplication::quit();  // else: UAC cancelled
    }

    // ----- members ---------------------------------------------------------
    Theme m_theme = makeTheme(true);  // must be declared before the delegate uses it
    const QStringList m_headerBase = { "Name", "PID", "CPU", "Memory", "Threads", "Status" };

    QStandardItemModel m_model;
    ProcFilter* m_proxy = nullptr;
    ProcDelegate* m_delegate = nullptr;
    QTableView* m_view = nullptr;
    QLineEdit* m_search = nullptr;
    QAction* m_searchAction = nullptr;
    QLabel* m_footer = nullptr;
    QPushButton* m_btnTheme = nullptr;
    QPushButton* m_btnLive = nullptr;
    QPushButton* m_btnRefresh = nullptr;
    QPushButton* m_btnSuspend = nullptr;
    QPushButton* m_btnResume = nullptr;
    QPushButton* m_btnKill = nullptr;
    QAction* m_actKill = nullptr;
    QAction* m_actSuspend = nullptr;
    QAction* m_actResume = nullptr;
    Card m_cardCpu, m_cardMem, m_cardProc;
    QTimer m_timer;

    QElapsedTimer m_clock;
    qint64 m_prevNs = 0;
    QHash<quint32, quint64> m_prevCpu;
    quint64 m_prevSysTotal = 0;
    quint64 m_prevSysIdle = 0;
    int m_cores = 1;
};

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);
    app.setStyle(QStringLiteral("Fusion"));
    MainWindow w;
    w.show();
    return app.exec();
}
