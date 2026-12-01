// Copyright (c) 2014-2019 The Bitcoin Core developers
// Copyright (c) 2026 The DigiWage developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#ifndef BITCOIN_QT_NETWORKSTYLE_H
#define BITCOIN_QT_NETWORKSTYLE_H

#include <QIcon>
#include <QPixmap>
#include <QString>

/* Coin network-specific GUI style information */
class NetworkStyle
{
public:
    /** Get style associated with provided network id, or 0 if not known */
    static const NetworkStyle* instantiate(const std::string& networkId);

    const QString &getAppName() const { return appName; }
    const QIcon &getAppIcon() const { return appIcon; }
    const QIcon &getTrayAndWindowIcon() const { return trayAndWindowIcon; }
    const QString &getTitleAddText() const { return titleAddText; }
    //! Same hue-shift/saturation-reduction applied to the app icon for this
    //! network; used to tint the rest of the UI's accent colour to match.
    int getIconColorHueShift() const { return m_iconColorHueShift; }
    int getIconColorSaturationReduction() const { return m_iconColorSaturationReduction; }

    //! Hue-rotate/desaturate a pixmap the same way the app icon is tinted per
    //! network. Shared with StyleSheet, which uses it to re-tint the accent-
    //! coloured checkbox/radio button indicator images (those are baked PNGs,
    //! not stylesheet colours, so the @accent@ token substitution can't reach
    //! them). hueShift == 0 returns src unchanged.
    static QPixmap tintPixmap(const QPixmap &src, int hueShift, int satReduction);

private:
    NetworkStyle(const QString &appName, const int iconColorHueShift, const int iconColorSaturationReduction, const char *titleAddText);

    QString appName;
    QIcon appIcon;
    QIcon trayAndWindowIcon;
    QString titleAddText;
    int m_iconColorHueShift;
    int m_iconColorSaturationReduction;
};

#endif // BITCOIN_QT_NETWORKSTYLE_H
