#pragma once

#include <QObject>

class TestNetwork : public QObject {
    Q_OBJECT

   private Q_SLOTS:
    void initTestCase();
    void testQOwnNotesApiDiscovery();
    void testNextcloudServerStatus();
    void testNextcloudDeckCalendarUrl_data();
    void testNextcloudDeckCalendarUrl();
    void testCalendarWrite_data();
    void testCalendarWrite();
    void testCalendarReadFailurePreservesICS();
#ifndef Q_OS_LINUX
    void testSSL();
#endif
};
