// Drives LiveFeed with a fake TWS: contract lookup, subscriptions and ticks.
#include <atomic>

#include "FakeTws.h"
#include "market/LiveFeed.h"

#include "CancelTickByTick.pb.h"
#include "ContractData.pb.h"
#include "ContractDataEnd.pb.h"
#include "ContractDataRequest.pb.h"
#include "MarketDataRequest.pb.h"
#include "TickByTickData.pb.h"
#include "TickByTickRequest.pb.h"

namespace {
    template<typename T>
    T expect(const int fd, const int msgId) {
        std::string body;
        CHECK(fake::readFrame(fd, body));
        CHECK(core::fromProtobufMsgId(static_cast<int>(core::MessageFramer::readBigEndian32(body.data()))) == msgId);
        T message;
        CHECK(message.ParseFromString(body.substr(4)));
        return message;
    }

    void sendContract(const int fd, const int reqId, const std::string &symbol, const std::string &expiry) {
        protobuf::ContractData data;
        data.set_reqid(reqId);
        data.mutable_contract()->set_localsymbol(symbol);
        data.mutable_contract()->set_lasttradedateorcontractmonth(expiry);
        fake::writeMessage(fd, core::kInContractData, data);
    }
}

int main() {
    std::atomic<bool> served{false};
    fake::FakeTws tws([&](const int fd) {
        fake::sendNextValidId(fd);

        const auto lookup = expect<protobuf::ContractDataRequest>(fd, core::kOutContractData);
        CHECK(lookup.contract().symbol() == "ES" && lookup.contract().sectype() == "FUT");
        CHECK(lookup.contract().exchange() == "CME" && lookup.contract().multiplier() == 50);
        sendContract(fd, lookup.reqid(), "LATER", "20990618");
        sendContract(fd, lookup.reqid(), "EXPIRED", "20000317");
        sendContract(fd, lookup.reqid(), "FRONT", "20990319");
        protobuf::ContractDataEnd end;
        end.set_reqid(lookup.reqid());
        fake::writeMessage(fd, core::kInContractDataEnd, end);

        const auto quotes = expect<protobuf::MarketDataRequest>(fd, core::kOutMarketData);
        CHECK(quotes.contract().localsymbol() == "FRONT" && quotes.genericticklist() == "101");
        const auto bidAsk = expect<protobuf::TickByTickRequest>(fd, core::kOutTickByTick);
        CHECK(bidAsk.ticktype() == "BidAsk" && bidAsk.contract().localsymbol() == "FRONT");
        const auto last = expect<protobuf::TickByTickRequest>(fd, core::kOutTickByTick);
        CHECK(last.ticktype() == "Last");

        protobuf::TickByTickData quote;
        quote.set_reqid(bidAsk.reqid());
        auto *q = quote.mutable_historicaltickbidask();
        q->set_time(1767000000);
        q->set_pricebid(6000.00);
        q->set_priceask(6000.25);
        fake::writeMessage(fd, core::kInTickByTick, quote);

        protobuf::TickByTickData trade;
        trade.set_reqid(last.reqid());
        auto *t = trade.mutable_historicalticklast();
        t->set_time(1767000000);
        t->set_price(6000.25);
        t->set_size("3");
        fake::writeMessage(fd, core::kInTickByTick, trade); // at the ask: a buy
        t->set_price(6000.00);
        t->set_size("2");
        fake::writeMessage(fd, core::kInTickByTick, trade); // at the bid: a sell
        served = true;
    });

    const auto profile = footprint::esMes();
    market::MarketState state(profile);
    {
        market::LiveFeed feed(state, tws.options());
        feed.start();
        CHECK(fake::eventually([&] {
            const auto snapshot = state.classifier.snapshot();
            return served && snapshot.current && snapshot.current->tradeCount == 2;
        }));
        const auto bar = *state.classifier.snapshot().current;
        CHECK(bar.volume() == footprint::toQuantity(5));
        CHECK(bar.delta() == footprint::toQuantity(1));
        const auto prices = state.prices();
        CHECK(prices.bid == 6000.00 && prices.ask == 6000.25 && prices.current == 6000.00);
    }
    std::cout << "live feed OK\n";
}
