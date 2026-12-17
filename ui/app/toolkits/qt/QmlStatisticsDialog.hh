// Copyright (C) 2025 Rob Caelers <rob.caelers@gmail.com>
// All rights reserved.
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.

#ifndef QML_STATISTICS_DIALOG_HH
#define QML_STATISTICS_DIALOG_HH

#ifndef Q_MOC_RUN
#include <cstdint>
#include <memory>

#include <QObject>
#include <QQuickView>
#include <QString>
#include <QTimer>
#include <QVariantList>
#include <QVariantMap>

#include "stats/IStatistics.hh"
#include "stats/UsageHistory.hh"
#include "ui/IApplicationContext.hh"
#endif

// ── StatisticsBridge ──────────────────────────────────────────────────────────
// QObject bridge exposing statistics data and navigation state to the QML layer.

class StatisticsBridge : public QObject
{
  Q_OBJECT

  // ── Calendar ──────────────────────────────────────────────────────────────
  Q_PROPERTY(int calendarYear READ calendarYear NOTIFY calendarChanged)
  Q_PROPERTY(int calendarMonth READ calendarMonth NOTIFY calendarChanged)
  Q_PROPERTY(QString calendarMonthYearText READ calendarMonthYearText NOTIFY calendarChanged)
  Q_PROPERTY(QVariantList calendarCells READ calendarCells NOTIFY calendarChanged)

  // ── Selected day ──────────────────────────────────────────────────────────
  Q_PROPERTY(QString selectedDateText READ selectedDateText NOTIFY dataChanged)

  // ── Navigation ────────────────────────────────────────────────────────────
  Q_PROPERTY(bool canGoBack READ canGoBack NOTIFY navChanged)
  Q_PROPERTY(bool canGoForward READ canGoForward NOTIFY navChanged)
  Q_PROPERTY(bool canGoFirst READ canGoFirst NOTIFY navChanged)
  Q_PROPERTY(bool canGoLast READ canGoLast NOTIFY navChanged)

  // ── Break statistics ──────────────────────────────────────────────────────
  Q_PROPERTY(QVariantList breakStats READ breakStats NOTIFY dataChanged)

  // ── Usage ─────────────────────────────────────────────────────────────────
  Q_PROPERTY(QString dailyUsage READ dailyUsage NOTIFY dataChanged)
  Q_PROPERTY(QString weeklyUsage READ weeklyUsage NOTIFY dataChanged)
  Q_PROPERTY(QString monthlyUsage READ monthlyUsage NOTIFY dataChanged)

  // ── Usage chart & history ─────────────────────────────────────────────────
  Q_PROPERTY(int activeTab READ activeTab WRITE setActiveTab NOTIFY tabChanged)
  Q_PROPERTY(int usagePeriod READ usagePeriod WRITE setUsagePeriod NOTIFY usageChanged)
  Q_PROPERTY(QString usageRangeText READ usageRangeText NOTIFY usageChanged)
  Q_PROPERTY(QString usageTotalText READ usageTotalText NOTIFY usageChanged)
  Q_PROPERTY(QString usageAverageText READ usageAverageText NOTIFY usageChanged)
  Q_PROPERTY(QString usagePeakText READ usagePeakText NOTIFY usageChanged)
  Q_PROPERTY(qint64 usageScaleMaxSeconds READ usageScaleMaxSeconds NOTIFY usageChanged)
  Q_PROPERTY(QVariantList usageYAxisTicks READ usageYAxisTicks NOTIFY usageChanged)
  Q_PROPERTY(QVariantList usageBuckets READ usageBuckets NOTIFY usageChanged)

public:
  explicit StatisticsBridge(workrave::stats::IStatistics::Ptr statistics,
                            std::shared_ptr<IApplicationContext> app,
                            QObject *parent = nullptr);

  // Property accessors
  int calendarYear() const
  {
    return calendar_year_;
  }
  int calendarMonth() const
  {
    return calendar_month_;
  }
  QString calendarMonthYearText() const;
  QVariantList calendarCells() const;

  QString selectedDateText() const
  {
    return selected_date_text_;
  }

  bool canGoBack() const
  {
    return can_go_back_;
  }
  bool canGoForward() const
  {
    return can_go_forward_;
  }
  bool canGoFirst() const
  {
    return can_go_first_;
  }
  bool canGoLast() const
  {
    return can_go_last_;
  }

  QVariantList breakStats() const
  {
    return break_stats_;
  }

  QString dailyUsage() const
  {
    return daily_usage_;
  }
  QString weeklyUsage() const
  {
    return weekly_usage_;
  }
  QString monthlyUsage() const
  {
    return monthly_usage_;
  }

  int activeTab() const
  {
    return active_tab_;
  }
  void setActiveTab(int tab);

  int usagePeriod() const
  {
    return static_cast<int>(usage_period_);
  }
  void setUsagePeriod(int period);

  QString usageRangeText() const
  {
    return usage_range_text_;
  }
  QString usageTotalText() const
  {
    return usage_total_text_;
  }
  QString usageAverageText() const
  {
    return usage_average_text_;
  }
  QString usagePeakText() const
  {
    return usage_peak_text_;
  }
  qint64 usageScaleMaxSeconds() const
  {
    return usage_scale_max_seconds_;
  }
  QVariantList usageYAxisTicks() const
  {
    return usage_y_axis_ticks_;
  }
  QVariantList usageBuckets() const
  {
    return usage_buckets_;
  }

  // Invokable actions
  Q_INVOKABLE void goBack();
  Q_INVOKABLE void goForward();
  Q_INVOKABLE void goFirst();
  Q_INVOKABLE void goLast();
  Q_INVOKABLE void selectDate(int y, int m, int d);
  Q_INVOKABLE void selectBucket(int y, int m, int d, int endY, int endM, int endD);
  Q_INVOKABLE void prevMonth();
  Q_INVOKABLE void nextMonth();
  Q_INVOKABLE void deleteAllHistory();
  Q_INVOKABLE void tick();

Q_SIGNALS:
  void calendarChanged();
  void dataChanged();
  void navChanged();
  void tabChanged();
  void usageChanged();
  void deleteCompleted(bool success);

private:
  using Date = workrave::stats::IStatistics::Date;

  Date selectedDate() const;
  void selectDate(const Date &date);
  void updateNavigation();
  void updateStats();
  void updateWeekUsage();
  void updateMonthUsage();
  void updateUsageChart();
  void clearStats();

  static QString formatTime(int64_t secs);

  workrave::stats::IStatistics::Ptr statistics_;
  std::shared_ptr<IApplicationContext> app_;

  // Calendar state
  int calendar_year_{0};
  int calendar_month_{0};

  // Currently displayed day
  int selected_year_{0};
  int selected_month_{0};
  int selected_day_{0};

  // Navigation state, derived from the dates that have statistics
  bool can_go_back_{false};
  bool can_go_forward_{false};
  bool can_go_first_{false};
  bool can_go_last_{false};

  // Cached property values
  QString selected_date_text_;
  QVariantList break_stats_;
  QString daily_usage_;
  QString weekly_usage_;
  QString monthly_usage_;

  // Usage chart & history tab state
  int active_tab_{0};
  workrave::stats::UsagePeriod usage_period_{workrave::stats::UsagePeriod::Daily};
  bool usage_includes_today_{false};
  QString usage_range_text_;
  QString usage_total_text_;
  QString usage_average_text_;
  QString usage_peak_text_;
  qint64 usage_scale_max_seconds_{3600};
  QVariantList usage_y_axis_ticks_;
  QVariantList usage_buckets_;
};

// ── QmlStatisticsDialog ───────────────────────────────────────────────────────
// Owns a QQuickView and a StatisticsBridge; presents the statistics window.

class QmlStatisticsDialog : public QObject
{
  Q_OBJECT

public:
  explicit QmlStatisticsDialog(std::shared_ptr<IApplicationContext> app, QObject *parent = nullptr);
  ~QmlStatisticsDialog() override;

  void show();
  void raise();
  bool is_visible() const;

Q_SIGNALS:
  void signal_visibility_changed(bool visible);

private:
  StatisticsBridge *bridge_{nullptr};
  QQuickView *view_{nullptr};
  QTimer *timer_{nullptr};
};

#endif // QML_STATISTICS_DIALOG_HH
