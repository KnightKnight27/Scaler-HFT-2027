
#ifndef FLATBUFFERS_GENERATED_QUOTE_MARKET_H_
#define FLATBUFFERS_GENERATED_QUOTE_MARKET_H_

#include "flatbuffers/flatbuffers.h"

static_assert(FLATBUFFERS_VERSION_MAJOR == 2 &&
              FLATBUFFERS_VERSION_MINOR == 0 &&
              FLATBUFFERS_VERSION_REVISION == 8,
             "Non-compatible flatbuffers version included");

namespace market {

struct Quote;
struct QuoteBuilder;

struct Quote FLATBUFFERS_FINAL_CLASS : private flatbuffers::Table {
  typedef QuoteBuilder Builder;
  enum FlatBuffersVTableOffset FLATBUFFERS_VTABLE_UNDERLYING_TYPE {
    VT_INSTRUMENT = 4,
    VT_BID = 6,
    VT_ASK = 8,
    VT_SEND_TSC = 10
  };
  const flatbuffers::String *instrument() const {
    return GetPointer<const flatbuffers::String *>(VT_INSTRUMENT);
  }
  float bid() const {
    return GetField<float>(VT_BID, 0.0f);
  }
  float ask() const {
    return GetField<float>(VT_ASK, 0.0f);
  }
  uint64_t send_tsc() const {
    return GetField<uint64_t>(VT_SEND_TSC, 0);
  }
  bool Verify(flatbuffers::Verifier &verifier) const {
    return VerifyTableStart(verifier) &&
           VerifyOffset(verifier, VT_INSTRUMENT) &&
           verifier.VerifyString(instrument()) &&
           VerifyField<float>(verifier, VT_BID, 4) &&
           VerifyField<float>(verifier, VT_ASK, 4) &&
           VerifyField<uint64_t>(verifier, VT_SEND_TSC, 8) &&
           verifier.EndTable();
  }
};

struct QuoteBuilder {
  typedef Quote Table;
  flatbuffers::FlatBufferBuilder &fbb_;
  flatbuffers::uoffset_t start_;
  void add_instrument(flatbuffers::Offset<flatbuffers::String> instrument) {
    fbb_.AddOffset(Quote::VT_INSTRUMENT, instrument);
  }
  void add_bid(float bid) {
    fbb_.AddElement<float>(Quote::VT_BID, bid, 0.0f);
  }
  void add_ask(float ask) {
    fbb_.AddElement<float>(Quote::VT_ASK, ask, 0.0f);
  }
  void add_send_tsc(uint64_t send_tsc) {
    fbb_.AddElement<uint64_t>(Quote::VT_SEND_TSC, send_tsc, 0);
  }
  explicit QuoteBuilder(flatbuffers::FlatBufferBuilder &_fbb)
        : fbb_(_fbb) {
    start_ = fbb_.StartTable();
  }
  flatbuffers::Offset<Quote> Finish() {
    const auto end = fbb_.EndTable(start_);
    auto o = flatbuffers::Offset<Quote>(end);
    return o;
  }
};

inline flatbuffers::Offset<Quote> CreateQuote(
    flatbuffers::FlatBufferBuilder &_fbb,
    flatbuffers::Offset<flatbuffers::String> instrument = 0,
    float bid = 0.0f,
    float ask = 0.0f,
    uint64_t send_tsc = 0) {
  QuoteBuilder builder_(_fbb);
  builder_.add_send_tsc(send_tsc);
  builder_.add_ask(ask);
  builder_.add_bid(bid);
  builder_.add_instrument(instrument);
  return builder_.Finish();
}

inline flatbuffers::Offset<Quote> CreateQuoteDirect(
    flatbuffers::FlatBufferBuilder &_fbb,
    const char *instrument = nullptr,
    float bid = 0.0f,
    float ask = 0.0f,
    uint64_t send_tsc = 0) {
  auto instrument__ = instrument ? _fbb.CreateString(instrument) : 0;
  return market::CreateQuote(
      _fbb,
      instrument__,
      bid,
      ask,
      send_tsc);
}

inline const market::Quote *GetQuote(const void *buf) {
  return flatbuffers::GetRoot<market::Quote>(buf);
}

inline const market::Quote *GetSizePrefixedQuote(const void *buf) {
  return flatbuffers::GetSizePrefixedRoot<market::Quote>(buf);
}

inline bool VerifyQuoteBuffer(
    flatbuffers::Verifier &verifier) {
  return verifier.VerifyBuffer<market::Quote>(nullptr);
}

inline bool VerifySizePrefixedQuoteBuffer(
    flatbuffers::Verifier &verifier) {
  return verifier.VerifySizePrefixedBuffer<market::Quote>(nullptr);
}

inline void FinishQuoteBuffer(
    flatbuffers::FlatBufferBuilder &fbb,
    flatbuffers::Offset<market::Quote> root) {
  fbb.Finish(root);
}

inline void FinishSizePrefixedQuoteBuffer(
    flatbuffers::FlatBufferBuilder &fbb,
    flatbuffers::Offset<market::Quote> root) {
  fbb.FinishSizePrefixed(root);
}

}  // namespace market

#endif  // FLATBUFFERS_GENERATED_QUOTE_MARKET_H_
