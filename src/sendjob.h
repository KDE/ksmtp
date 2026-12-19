/*
  SPDX-FileCopyrightText: 2010 BetterInbox <contact@betterinbox.com>
  SPDX-FileContributor: Christophe Laveault <christophe@betterinbox.com>
  SPDX-FileContributor: Gregory Schlomoff <gregory.schlomoff@gmail.com>

  SPDX-License-Identifier: LGPL-2.1-or-later
*/

#pragma once

#include "ksmtp_export.h"

#include "job.h"

namespace KSmtp
{
class SendJobPrivate;
/*!
 * \class KSmtp::SendJob
 * \inmodule KSMTP
 * \inheaderfile KSMTP/SendJob
 *
 * \brief The SendJob class
 */
class KSMTP_EXPORT SendJob : public Job
{
    Q_OBJECT
    Q_DECLARE_PRIVATE(SendJob)

public:
    /*!
     */
    explicit SendJob(Session *session);

    /*!
     * Sets the sender address used in MAIL FROM.
     *
     * \a from can be a bare address or a "Display Name <address>" string, in which
     * case only the part between angle brackets is used.
     */
    void setFrom(const QString &from);

    /*!
     * Adds \a recipients to the envelope, each sent as RCPT TO.
     *
     * Entries can be bare addresses or "Display Name <address>" strings. Empty entries are skipped.
     */
    void addRecipients(const QStringList &recipients);

    /*!
     * Set the actual message data.
     */
    void setData(const QByteArray &data);

    /*!
     * Returns size of the encoded message data.
     */
    [[nodiscard]] int size() const;

    /*!
     * Set Delivery Status Notification.
     */
    void setDeliveryStatusNotification(bool b);

protected:
    /*!
     */
    void doStart() override;
    /*!
     */
    void handleResponse(const ServerResponse &r) override;
};
}
