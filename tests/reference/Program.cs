// Runs the ORIGINAL C# footprint code on a tick file (format in ../Replay.cpp).
using System;
using System.Globalization;
using System.IO;
using System.Text.Json;
using System.Text.Json.Nodes;
using FootPrintTrader.Configuration;
using FootPrintTrader.Domain.Footprint;
using FootPrintTrader.UI.Rendering;

var market = MarketPresets.EsMes;
var classifier = new FootprintClassifier(market.TickSize, market.BarIntervalSeconds,
    prevQuoteWindow: TimeSpan.FromMilliseconds(long.Parse(args[1])));
var analyzer = new FootprintAnalyzer();
double D(string s) => double.Parse(s, CultureInfo.InvariantCulture);

foreach (var line in File.ReadLines(args[0]))
{
    var f = line.Split(' ');
    if (f[0] == "Q") classifier.OnQuote(long.Parse(f[1]), D(f[2]), D(f[3]));
    else if (f[0] == "T")
        classifier.OnTrade(long.Parse(f[1]), D(f[2]), decimal.Parse(f[3], CultureInfo.InvariantCulture), f[4] == "1");
    else
    {
        var render = FootprintRenderBuilder.Build(classifier.GetSnapshot(), market.TickSize, D(f[1]), market, analyzer);
        var json = JsonSerializer.SerializeToNode(render, FootprintRenderBuilder.JsonOptions)!.AsObject();
        var s = classifier.GetStats();
        json["stats"] = new JsonArray(s.Aggressor, s.PrevQuote, s.MidRule, s.TickRule, s.Carry,
            s.Unreported, s.RejectedQuotes, s.RejectedTrades);
        Console.WriteLine(json.ToJsonString());
    }
}
