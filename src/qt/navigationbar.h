// Copyright (c) 2017-2023 The Qtum Core developers
// Copyright (c) 2026 The DigiWage developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_NAVIGATIONBAR_H
#define BITCOIN_QT_NAVIGATIONBAR_H

#include <QWidget>
#include <QAction>
#include <QList>
#include <QMap>
#include <QPixmap>
#include <QSize>

class QHBoxLayout;
class QToolButton;

/**
 * @brief The NavigationBar class Custom control for navigation bar
 */
class NavigationBar : public QWidget
{
    Q_OBJECT
public:
    /**
     * @brief NavigationBar Constructor
     * @param parent Parent widget
     */
    explicit NavigationBar(QWidget *parent = 0);

    /**
     * @brief addAction Add action to the navigation bar
     * @param action Action to add
     */
    void addAction(QAction *action);

    /**
     * @brief addGroup Add group of actions
     * @param list List of actions
     * @param icon Icon for the group of actions
     * @param text Text for the group of actions
     * @return New action associated with the group
     */
    QAction *addGroup(QList<QAction*> list, const QIcon &icon, const QString &text);

    /**
     * @brief addGroup Add group of actions
     * @param list List of actions
     * @param text Text for the group of actions
     * @return New action associated with the group
     */
    QAction *addGroup(QList<QAction*> list, const QString &text);

    /**
     * @brief mapGroup Map the action with group
     * @param action Action result of group creation
     * @param list List of group actions
     */
    void mapGroup(QAction* action, QList<QAction*> list);

    /**
     * @brief buildUi Construct the layout of the composite GUI control
     */
    void buildUi();

    /**
     * @brief setLogo Set the pixmap shown in the sidebar header (e.g. the
     * network-tinted icon for testnet/regtest). Call before buildUi().
     */
    void setLogo(const QPixmap& logo);

    /**
     * @brief setCollapsed Collapse the bar to icon-only (or restore it) and remember it.
     */
    void setCollapsed(bool collapsed, bool remember = true);
    /** Collapse automatically while the window is narrow (not saved), and restore
     *  when it widens again unless the user collapsed the bar. */
    void setNarrow(bool narrow);
    bool isCollapsed() const { return m_collapsed; }

Q_SIGNALS:
    /**
     * @brief resized Signal that the size is changed
     */
    void resized(const QSize&);

    /**
     * @brief collapsedChanged Emitted when the sidebar is collapsed or expanded
     */
    void collapsedChanged(bool collapsed);

public Q_SLOTS:
    /**
     * @brief onSubBarClick Activate the sub-navigation bar
     */
    void onSubBarClick(bool);

    /**
     * @brief setToolButtonStyle Set the style for the tool buttons
     * @param toolButtonStyle Tool button style
     */
    void setToolButtonStyle(Qt::ToolButtonStyle toolButtonStyle);

protected:
    void resizeEvent(QResizeEvent * evt) override;

private:

    /**
     * @brief setSubBar Set the component be sub-navigation bar
     * @param subBar Is the component sub-navigation bar
     */
    void setSubBar(bool subBar);

    QList<QAction*> m_actions;
    QMap<QAction*, QList<QAction*>> m_groups;
    Qt::ToolButtonStyle m_toolStyle;
    bool m_subBar;
    bool m_built;
    int m_logoSpace;
    QPixmap m_logoPixmap{QStringLiteral(":/icons/bitcoin")};
    bool m_collapsed{false};
    bool m_autoCollapsed{false};
    QHBoxLayout* m_headerLayout{nullptr};
    QToolButton* m_collapseButton{nullptr};
    QMap<QAction*, NavigationBar*> m_subBars;
};

#endif // BITCOIN_QT_NAVIGATIONBAR_H

