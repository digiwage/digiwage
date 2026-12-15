// Copyright (c) 2018-2023 The Qtum Core developers
// Copyright (c) 2026 The DigiWage developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.
#ifndef BITCOIN_QT_DIGIWAGEVERSIONCHECKER_H
#define BITCOIN_QT_DIGIWAGEVERSIONCHECKER_H

#include <QObject>
#include <QStringList>

class QNetworkAccessManager;
class QNetworkReply;

#define DIGIWAGE_RELEASES "https://github.com/digiwage/digiwage/releases"
#define DIGIWAGE_RELEASES_API "https://api.github.com/repos/digiwage/digiwage/releases?per_page=30"

class Version {

public:
    int _major;
    int _minor;
    int _revision;

    Version(){
        SetNull();
    }

    Version(int maj, int min, int rev){
        SetNull();

        _major = maj;
        _minor = min;
        _revision = rev;
    }

    Version(QString str){
        SetNull();

        QStringList parts = str.split(".");

        if(!parts.isEmpty())
            _major = parts[0].toInt();
        if(parts.length() > 1)
            _minor = parts[1].toInt();
        if(parts.length() > 2)
            _revision = parts[2].toInt();
    }

    Version(const Version &v){
        _major = v._major;
        _minor = v._minor;
        _revision = v._revision;
    }

    bool operator >(const Version& other) const
    {
        return compareAll(other) > 0;
    }

    bool operator <(const Version& other) const
    {
        return compareAll(other) < 0;
    }

    bool operator ==(const Version& other) const
    {
        return compareAll(other) == 0;
    }

    void SetNull()
    {
        _major = 0;
        _minor = 0;
        _revision = 0;
    }

private:
    int compare(int first, int second) const
    {
        int diff = first - second;
        return diff > 0 ? 1 : diff < 0 ? -1 : 0;
    }
    int compareAll(const Version& other) const
    {
        return 4 * compare(_major, other._major) +
               2 * compare(_minor, other._minor) +
               compare(_revision, other._revision);
    }
};

class DigiWageVersionChecker : public QObject
{
    Q_OBJECT
public:
    explicit DigiWageVersionChecker(QObject *parent = nullptr);
    ~DigiWageVersionChecker();

    /** Start a background check. Emits newVersionAvailable() if a newer release exists. Never blocks. */
    void checkAsync();

    /** Highest version found in a GitHub releases API response (exposed for tests). */
    static Version parseReleases(const QByteArray& json);

Q_SIGNALS:
    void newVersionAvailable(const QString& version);

private:
    void onFinished(QNetworkReply* reply);

    QNetworkAccessManager* m_manager = nullptr;
    Version currentVersion;
};

#endif // BITCOIN_QT_DIGIWAGEVERSIONCHECKER_H
