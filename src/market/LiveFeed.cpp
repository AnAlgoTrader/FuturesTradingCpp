#include "market/LiveFeed.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>

namespace market {
    namespace {
        void log(const std::string &text) { std::fprintf(stderr, "[ib] %s\n", text.c_str()); }

        void logError(const std::string &what, const core::RequestError &error) {
            log(what + ": " + std::to_string(error.code) + " " + error.message);
        }

        struct SessionLog : observers::ConnectionObserver {
            static void print(const protobuf::ErrorMessage &m) {
                log(std::to_string(m.errorcode()) + " " + m.errormsg());
            }
            void onNotification(const protobuf::ErrorMessage &m) override { print(m); }
            void onWarning(const protobuf::ErrorMessage &m) override { print(m); }
            void onError(const protobuf::ErrorMessage &m) override { print(m); }
            void onConnectionClosed() override { log("connection closed; restart to reconnect"); }
        };

        struct Quotes : marketdata::QuoteObserver {
            explicit Quotes(MarketState &state) : state(state) {}
            void onQuote(const marketdata::Quote &q) override { state.onQuote(q.bid.value_or(0), q.ask.value_or(0)); }
            void onError(const core::RequestError &e) override { logError("quotes", e); }
            MarketState &state;
        };

        struct Ticks : marketdata::TickByTickObserver {
            explicit Ticks(MarketState &state) : state(state) {}
            void onBidAsk(const protobuf::HistoricalTickBidAsk &t) override {
                state.onBidAsk(t.time(), t.pricebid(), t.priceask());
            }
            void onTrade(const protobuf::HistoricalTickLast &t) override {
                state.onTrade(t.time(), t.price(), footprint::toQuantity(std::strtod(t.size().c_str(), nullptr)));
            }
            void onError(const core::RequestError &e) override { logError("tick-by-tick", e); }
            MarketState &state;
        };

        std::string expiry(const protobuf::ContractData &data) {
            const auto &contract = data.contract();
            const auto &date = contract.lasttradedateorcontractmonth().empty()
                                   ? contract.lasttradedate()
                                   : contract.lasttradedateorcontractmonth();
            return date.substr(0, 8);
        }

        std::string today() {
            const std::time_t now = std::time(nullptr);
            std::tm local{};
            localtime_r(&now, &local);
            char text[16];
            std::strftime(text, sizeof text, "%Y%m%d", &local);
            return text;
        }
    }

    LiveFeed::~LiveFeed() {
        if (thread_.joinable()) thread_.join(); // connect and lookups have timeouts
        client_.disconnect();
    }

    void LiveFeed::start() {
        client_.session().addObserver(std::make_shared<SessionLog>());
        thread_ = std::jthread([this] { run(); });
    }

    // Port of MarketDataService.StartAsync and ContractResolver.
    void LiveFeed::run() {
        const auto &profile = state_.profile;
        log("connecting to " + options_.host + ":" + std::to_string(options_.port));
        if (const auto connected = client_.connect(options_); !connected) {
            log("connect failed: " + std::to_string(connected.error().code) + " " + connected.error().message);
            return;
        }

        protobuf::Contract query;
        query.set_symbol(profile.dataSymbol);
        query.set_sectype(profile.securityType);
        query.set_currency(profile.currency);
        query.set_exchange(profile.exchange);
        query.set_multiplier(profile.dataMultiplier);
        const auto found = client_.contracts().details(query);
        if (!found) return logError("contract lookup", found.error());

        // Front month: the earliest expiry after today.
        const std::string now = today();
        const protobuf::ContractData *front = nullptr;
        for (const auto &data: *found)
            if (expiry(data) > now && (!front || expiry(data) < expiry(*front))) front = &data;
        if (!front) return log("no unexpired " + profile.dataSymbol + " contract found");

        // Subscribe using the conId resolved by the details lookup.
        protobuf::Contract contract;
        contract.set_conid(front->contract().conid());
        contract.set_exchange(front->contract().exchange());
        const std::string expiryText = expiry(*front);
        state_.setContractExpiry(expiryText);
        log("subscribing to " + front->contract().localsymbol() + " (conId " + std::to_string(contract.conid()) + "), expiry " + expiryText);

        auto &data = client_.marketData();
        if (const auto r = data.subscribeQuotes(contract, std::make_shared<Quotes>(state_), "101"); !r)
            logError("quotes", r.error());
        const auto ticks = std::make_shared<Ticks>(state_);
        for (const auto type: {marketdata::TickByTickType::BidAsk, marketdata::TickByTickType::Last})
            if (const auto r = data.subscribeTickByTick(contract, type, ticks, true); !r)
                logError("tick-by-tick", r.error());
    }
}
