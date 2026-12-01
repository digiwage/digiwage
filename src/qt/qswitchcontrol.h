// Copyright (c) 2019-2023 The Qtum Core developers
// Copyright (c) 2026 The DigiWage developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_QSWITCHCONTROL_H
#define BITCOIN_QT_QSWITCHCONTROL_H

#include <QAbstractButton>

class QVariantAnimation;

/** On/off switch, painted with the active appearance tokens (accent when on). */
class QSwitchControl : public QAbstractButton
{
    Q_OBJECT
public:
    QSwitchControl(QWidget *parent = nullptr);
    QSize sizeHint() const override;

public Q_SLOTS:
    void setChecked(bool);
    void onStatusChanged();

Q_SIGNALS:
    void mouseClicked();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void paintEvent(QPaintEvent *event) override;

private:
    QVariantAnimation *m_animation;
    qreal m_position{0}; // knob position: 0 = off, 1 = on
};

#endif // BITCOIN_QT_QSWITCHCONTROL_H
