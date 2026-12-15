// Copyright (c) 2017-2023 The Qtum Core developers
// Copyright (c) 2026 The DigiWage developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <qt/titlebar.h>
#include <qt/forms/ui_titlebar.h>
#include <qt/bitcoinunits.h>
#include <qt/optionsmodel.h>
#include <qt/tabbarinfo.h>

#include <QPixmap>
#include <qt/platformstyle.h>
#include <qt/styleSheet.h>
#include <qt/themedicon.h>
#include <QToolButton>
#include <QHBoxLayout>

namespace TitleBar_NS {
const int titleHeight = 40;
}
using namespace TitleBar_NS;

TitleBar::TitleBar(const PlatformStyle *platformStyle, QWidget *parent) :
    QWidget(parent),
    ui(new Ui::TitleBar)
{
    ui->setupUi(this);
    // Set size policy
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
    ui->tabWidget->setDrawBase(false);
    ui->tabWidget->setTabsClosable(true);
    setFixedHeight(titleHeight);
    m_iconCloseTab = platformStyle->MultiStatesIcon(":/icons/quit", PlatformStyle::PushButtonIcon);
    ui->lblBalance->setVisible(false);
    // The sidebar owns the top-left corner and shows the logo; no spacer here.
    ui->widgetLogo->setVisible(false);

    // Quick Light/Dark toggle at the right edge of the header
    QToolButton* themeToggle = new QToolButton(this);
    themeToggle->setObjectName("themeToggle");
    themeToggle->setAutoRaise(true);
    themeToggle->setIconSize(QSize(18, 18));
    themeToggle->setAccessibleName(tr("Toggle appearance"));
    themeToggle->setCursor(Qt::PointingHandCursor);
    auto refreshToggle = [themeToggle]() {
        const bool dark = StyleSheet::instance().isDark();
        themeToggle->setIcon(ThemedIcon::create(dark ? ":/icons/sun" : ":/icons/moon", ThemedIcon::Button));
        themeToggle->setToolTip(dark ? tr("Switch to light mode") : tr("Switch to dark mode"));
    };
    refreshToggle();
    connect(themeToggle, &QToolButton::clicked, [] { StyleSheet::instance().toggleMode(); });
    connect(StyleSheet::instance().notifier(), &StyleSheetNotifier::modeChanged, this, [this]{ refreshThemeIcons(); });
    m_refreshToggle = refreshToggle;
    layout()->addWidget(themeToggle);
}

TitleBar::~TitleBar()
{
    delete ui;
}

#ifdef ENABLE_WALLET
void TitleBar::setModel(WalletModel *model)
{
    m_model = model;
    if(m_models.count(m_model))
    {
        setBalanceLabel(m_models[m_model]);
    }
}
#endif

void TitleBar::setTabBarInfo(QObject *info)
{
    if(m_tab)
    {
        m_tab->detach();
    }

    if(info && info->inherits("TabBarInfo"))
    {
        TabBarInfo* tab = (TabBarInfo*)info;
        m_tab = tab;
        m_tab->attach(ui->tabWidget, &m_iconCloseTab);
    }
    refreshVisibility();
}

void TitleBar::refreshVisibility()
{
    bool needed = ui->tabWidget->count() > 0;
    for (QComboBox* selector : findChildren<QComboBox*>()) needed |= selector->isVisibleTo(this);
    // The theme toggle stays in this bar where the menu bar is native (macOS)
    if (QWidget* toggle = findChild<QWidget*>("themeToggle", Qt::FindDirectChildrenOnly)) needed |= toggle->parentWidget() == this;
    QWidget* container = parentWidget() && parentWidget()->inherits("QDockWidget") ? parentWidget() : this;
    container->setVisible(needed);
}

bool TitleBar::eventFilter(QObject* obj, QEvent* event)
{
    if (event->type() == QEvent::Show || event->type() == QEvent::Hide) refreshVisibility();
    return QWidget::eventFilter(obj, event);
}

#ifdef ENABLE_WALLET
void TitleBar::setBalance(const interfaces::WalletBalances& balances)
{
    QObject* _model = sender();
    if(m_models.count(_model))
    {
        m_models[_model] = balances;
        if(_model == m_model)
        {
            setBalanceLabel(balances);
        }
    }
}
#endif

void TitleBar::refreshThemeIcons() { if (m_refreshToggle) m_refreshToggle(); }

void TitleBar::on_navigationResized(const QSize &_size)
{
    ui->widgetLogo->setFixedWidth(_size.width());
}

#ifdef ENABLE_WALLET
void TitleBar::updateDisplayUnit()
{
    if(m_model && m_model->getOptionsModel())
    {
        ui->lblBalance->setText(BitcoinUnits::formatWithUnit(m_model->getOptionsModel()->getDisplayUnit(), m_models[m_model].balance));
    }
}
#endif

void TitleBar::setWalletSelector(QLabel *walletSelectorLabel, QComboBox *walletSelector)
{
    QLayout* layout = ui->widgetWallet->layout();

    if(walletSelectorLabel)
    {
        layout->addWidget(walletSelectorLabel);
    }

    if(walletSelector)
    {
        layout->addWidget(walletSelector);
        walletSelector->installEventFilter(this); // shown once a second wallet is loaded
    }
}

#ifdef ENABLE_WALLET
void TitleBar::addWallet(WalletModel *_model)
{
    if(_model)
    {
        m_models[_model] = _model->wallet().getBalances();
        connect(_model, &WalletModel::balanceChanged, this, &TitleBar::setBalance);
    }
}

void TitleBar::removeWallet(WalletModel *_model)
{
    if(_model)
    {
        disconnect(_model, &WalletModel::balanceChanged, this, &TitleBar::setBalance);
        m_models.erase(_model);
        if(m_models.size() == 0)
        {
            ui->lblBalance->setText("");
        }
    }
}

void TitleBar::setBalanceLabel(const interfaces::WalletBalances &balances)
{
    if(m_model && m_model->getOptionsModel())
    {
        ui->lblBalance->setText(BitcoinUnits::formatWithUnit(m_model->getOptionsModel()->getDisplayUnit(), balances.balance));
    }
}
#endif
