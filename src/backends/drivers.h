// SPDX-License-Identifier: GPL-3.0-or-later
// Raye Update > Optional updates: the drivers ubuntu-drivers knows for
// the devices of this PC, which one it recommends and which one is in.
// Installing and removing go through PackageKit, which asks for the
// administrator password itself.
//
// A driver whose kernel modules would have to be built on the machine
// is shown but not offered: with Secure Boot it needs a key enrolment
// screen, the same rule raye-drivers follows at the first start.
//
// For an NVIDIA card only the branch ubuntu-drivers recommends is shown,
// in its two kinds (open and NVIDIA's own kernel module): the older and
// newer branches and the data-centre ("-server") builds it also lists are
// not for games, and installing them one after the other ("install
// everything") left a PC on whichever came last. One NVIDIA driver at a
// time: while one is in, the others say to remove it first. A driver that
// is installed is always shown, so it can be removed.
//
// Ubuntu can publish an NVIDIA driver before Raye has the kernel modules for
// it. raye-driver-fit (of raye-base) finds the version that fits the modules
// Raye has, and a driver without one is not offered.
#pragma once

#include <QAbstractListModel>
#include <QHash>
#include <QPointer>
#include <QStringList>
#include <QtQml/qqmlregistration.h>

#include <functional>

class QProcess;
namespace PackageKit
{
class Transaction;
}

struct DriverEntry {
    QString device;      // "NVIDIA Corporation · GA106 [GeForce RTX 3060]"
    QString package;     // "nvidia-driver-580-open"
    QString modules;     // signed kernel modules that come with it, may be empty
    bool recommended = false;
    bool free = false;
    bool builtin = false;
    bool installed = false;
    // another NVIDIA driver is installed: remove it before this one
    bool otherInstalled = false;
    // an NVIDIA driver while the Raye kernel runs and the repository has no
    // modules Raye signed for it (Ubuntu's only load on Ubuntu's kernel)
    bool rayeKernel = false;
    // older NVIDIA GPU (e.g. Fermi/Kepler GT 440, GT 730) whose proprietary
    // driver is no longer supported on modern kernels/Wayland: stays on nouveau
    bool legacyNvidia = false;
    // GeForce RTX 50 and newer: only NVIDIA's open driver runs this card
    bool openOnly = false;
};

class DriverUpdates : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged)
    Q_PROPERTY(bool checking READ checking NOTIFY checkingChanged)
    // false when ubuntu-drivers is not on this system
    Q_PROPERTY(bool supported READ supported CONSTANT)
    // the package being installed or removed, "" when none
    Q_PROPERTY(QString busyPackage READ busyPackage NOTIFY busyChanged)
    Q_PROPERTY(bool busyRemoving READ busyRemoving NOTIFY busyChanged)
    Q_PROPERTY(int busyPercent READ busyPercent NOTIFY busyChanged)
    // another program installs something: this waits until it is done
    Q_PROPERTY(bool busyWaiting READ busyWaiting NOTIFY busyChanged)

public:
    enum Roles {
        DeviceRole = Qt::UserRole + 1,
        PackageRole,
        RecommendedRole,
        InstalledRole,
        BuiltinRole,
        // "installable", "installed", "builtin", "unsigned", "other", "kernel", "legacy"
        StateRole,
    };
    Q_ENUM(Roles)

    explicit DriverUpdates(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    bool checking() const { return m_checking; }
    bool supported() const;
    QString busyPackage() const { return m_busyPackage; }
    bool busyRemoving() const { return m_busyRemoving; }
    int busyPercent() const { return m_busyPercent; }
    bool busyWaiting() const { return m_busyWaiting; }

    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool install(const QString &package);
    Q_INVOKABLE bool remove(const QString &package);

    // `ubuntu-drivers devices`: one entry per driver, device by device
    static QList<DriverEntry> parseDevices(const QString &output);
    // `ubuntu-drivers list`: driver -> the package of its signed modules
    static QHash<QString, QString> parseModules(const QString &output);
    // `dpkg-query -W -f '${Package} ${db:Status-Abbrev}\n'`: installed names
    static QStringList parseInstalled(const QString &output);
    static QString stateOf(const DriverEntry &entry);
    // what to ask PackageKit for: the driver and its modules (and, for
    // NVIDIA, its Control Panel and PRIME, as raye-drivers installs them)
    static QStringList packagesOf(const DriverEntry &entry);
    // the entries the page shows, from all ubuntu-drivers lists and the
    // installed names and the running kernel's release; sets
    // otherInstalled and rayeKernel
    // available: the linux-modules-nvidia-*-raye packages apt knows
    static QList<DriverEntry> offered(const QList<DriverEntry> &all, const QStringList &installed,
                                      const QString &kernel = QString(), const QStringList &available = {},
                                      const QStringList &nvidiaGpus = {});
    static QStringList parseNvidiaLspci(const QString &output);
    // everything installed that belongs to an NVIDIA driver, and only to it.
    // Its modules and nvidia-kernel-common have to go with it: that one keeps
    // the built-in driver from starting
    static QStringList partsOf(const QString &driver, const QStringList &installed);
    // `raye-driver-fit packages`: "name;version;arch" lines -> PackageKit ids
    static QStringList parsePlan(const QString &output);
    // "linux-modules-nvidia-580-open-raye" -> "nvidia-driver-580-open", "" for others
    static QString driverOf(const QString &rayeModules);
    // why a PackageKit transaction failed, from its error code:
    // "offline", "busy", "cancelled" or "other"
    static QString reasonOf(int errorCode);

Q_SIGNALS:
    void countChanged();
    void checkingChanged();
    void busyChanged();
    // reason: "" when it went well, else one of reasonOf()'s or "notready";
    // message: what the system said, in English, may be empty
    void finished(const QString &package, bool removed, bool ok, const QString &reason, const QString &message);

private:
    void listed(const QString &devices, const QString &modules);
    void readInstalled();
    // takes the modules out of `available` that no driver in the lists fits,
    // one after the other, then shows the result
    void checkFit(const QStringList &installed, const QStringList &available, QStringList left);
    void show(const QStringList &installed, const QStringList &available = {});
    void run(const DriverEntry &entry, bool installing);
    void refreshLists(const DriverEntry &entry);
    void plan(const DriverEntry &entry);
    void findParts(const DriverEntry &entry);
    void resolve(const QStringList &names, bool installing);
    void change(const QStringList &ids, bool installing);
    // true: the other install gets some more time and `again` runs after it
    bool waitFor(const QString &reason, const std::function<void()> &again);
    void done(bool ok, const QString &reason = QString(), const QString &message = QString());
    const DriverEntry *find(const QString &package) const;

    QList<DriverEntry> m_all;      // everything ubuntu-drivers lists
    QList<DriverEntry> m_entries;  // what the page shows (offered)
    bool m_checking = false;
    QString m_busyPackage;
    bool m_busyRemoving = false;
    int m_busyPercent = 0;
    bool m_busyWaiting = false;
    int m_waits = 0;
    QPointer<QProcess> m_process;
    QPointer<PackageKit::Transaction> m_transaction;
};
