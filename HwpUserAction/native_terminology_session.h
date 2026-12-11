#pragma once

#include <cstdint>
#include <string>

// Supplied by the host adapter only when both values are independently trusted.
// A filename or an unchecked text/context match is not a document identity.
struct NativeTerminologyStamp {
 std::wstring document;
 std::uint64_t revision = 0;
 bool reliable = false;
};

enum class NativeTerminologySessionState { Ready, Scanning, Review, Applying, Results, Stale };

// This model does not discover document edits: an adapter must provide reliable,
// monotonic revisions and must report every untrusted or external change.
class NativeTerminologySession {
public:
 using State = NativeTerminologySessionState;

 State state() const { return state_; }
 bool internalChangePending() const { return internalChangePending_; }

 bool beginScan(const NativeTerminologyStamp& stamp) {
  if (busy()) return invalidate();
  if (!valid(stamp)) return invalidate();
  stamp_ = stamp;
  state_ = State::Scanning;
  return true;
 }

 bool finishScan(const NativeTerminologyStamp& stamp) {
  if (state_ != State::Scanning || !same(stamp)) return invalidate();
  state_ = State::Review;
  return true;
 }

 // Checking freshness never proves correctness of an individual HWP range.
 // The adapter must also strictly verify the selected range and original text.
 bool canReview(const NativeTerminologyStamp& stamp) {
  if ((state_ != State::Review && state_ != State::Results) || !same(stamp))
   return invalidate();
  return true;
 }

 bool beginApply(const NativeTerminologyStamp& stamp) {
  if (state_ != State::Review || !same(stamp)) return invalidate();
  state_ = State::Applying;
  return true;
 }

 // Calls must bracket exactly one host operation. No callback may treat an
 // externally interleaved edit as an expected internal revision transition.
 bool beginInternalChange(const NativeTerminologyStamp& stamp) {
  if (state_ != State::Applying || internalChangePending_ || !same(stamp))
   return invalidate();
  internalChangePending_ = true;
  return true;
 }

 // verifiedExclusive must mean the adapter proved that only the intended
 // operation caused this transition; merely observing a changed revision is
 // insufficient. Failed/partially executed operations always invalidate.
 bool finishInternalChange(const NativeTerminologyStamp& stamp, bool succeeded,
                           bool verifiedExclusive) {
  if (state_ != State::Applying || !internalChangePending_ || !succeeded ||
      !verifiedExclusive || !valid(stamp) || stamp.document != stamp_.document ||
      stamp.revision <= stamp_.revision)
   return invalidate();
  stamp_ = stamp;
  internalChangePending_ = false;
  return true;
 }

 bool finishApply(const NativeTerminologyStamp& stamp) {
  if (state_ != State::Applying || internalChangePending_ || !same(stamp))
   return invalidate();
  state_ = State::Results;
  return true;
 }

 // Includes edit, undo/redo, document close/switch, dictionary/scope changes,
 // an uncertain revision, or a callback whose origin cannot be established.
 void invalidateResults() { invalidate(); }

private:
 static bool valid(const NativeTerminologyStamp& stamp) {
  return stamp.reliable && !stamp.document.empty();
 }
 bool same(const NativeTerminologyStamp& stamp) const {
  return valid(stamp) && stamp.document == stamp_.document && stamp.revision == stamp_.revision;
 }
 bool busy() const { return state_ == State::Scanning || state_ == State::Applying; }
 bool invalidate() {
  state_ = State::Stale;
  internalChangePending_ = false;
  stamp_ = {};
  return false;
 }

 State state_ = State::Ready;
 NativeTerminologyStamp stamp_;
 bool internalChangePending_ = false;
};
