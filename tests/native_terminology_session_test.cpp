#include "../HwpUserAction/native_terminology_session.h"
#include <cassert>

using State = NativeTerminologySessionState;
static NativeTerminologyStamp stamp(const wchar_t* document, std::uint64_t revision, bool reliable = true) {
 return {document, revision, reliable};
}

static void readyForApply(NativeTerminologySession& session) {
 assert(session.beginScan(stamp(L"document-A", 1)));
 assert(session.finishScan(stamp(L"document-A", 1)));
 assert(session.beginApply(stamp(L"document-A", 1)));
}

int main() {
 {
  NativeTerminologySession s;
  assert(s.state() == State::Ready);
  assert(s.beginScan(stamp(L"document-A", 1)));
  assert(s.finishScan(stamp(L"document-A", 1)));
  assert(s.canReview(stamp(L"document-A", 1)));
  assert(s.beginApply(stamp(L"document-A", 1)));
  assert(s.beginInternalChange(stamp(L"document-A", 1)));
  assert(s.internalChangePending());
  assert(s.finishInternalChange(stamp(L"document-A", 2), true, true));
  assert(s.beginInternalChange(stamp(L"document-A", 2)));
  assert(s.finishInternalChange(stamp(L"document-A", 4), true, true));
  assert(s.finishApply(stamp(L"document-A", 4)));
  assert(s.canReview(stamp(L"document-A", 4)));
  s.invalidateResults(); // user edit or undo invalidates result navigation
  assert(s.state() == State::Stale);
  assert(!s.canReview(stamp(L"document-A", 4)));
  assert(s.beginScan(stamp(L"document-A", 5))); // only a new scan recovers
 }
 {
  NativeTerminologySession s;
  assert(!s.beginScan(stamp(L"", 0)));
  assert(!s.beginScan(stamp(L"document-A", 0, false)));
  assert(s.beginScan(stamp(L"document-A", 1)));
  assert(!s.finishScan(stamp(L"document-B", 1)));
  assert(s.state() == State::Stale);
  assert(s.beginScan(stamp(L"document-A", 1)));
  assert(!s.finishScan(stamp(L"document-A", 2)));
 }
 {
  NativeTerminologySession s;
  assert(s.beginScan(stamp(L"document-A", 1)));
  assert(!s.beginScan(stamp(L"document-A", 1))); // scan re-entry
  assert(s.state() == State::Stale);
  readyForApply(s);
  assert(!s.beginApply(stamp(L"document-A", 1))); // apply re-entry
  assert(s.state() == State::Stale);
 }
 {
  NativeTerminologySession s;
  readyForApply(s);
  assert(s.beginInternalChange(stamp(L"document-A", 1)));
  assert(!s.beginInternalChange(stamp(L"document-A", 1))); // nested callback
  assert(!s.finishInternalChange(stamp(L"document-A", 2), true, true));
  assert(s.state() == State::Stale);
 }
 {
  NativeTerminologySession s;
  readyForApply(s);
  assert(s.beginInternalChange(stamp(L"document-A", 1)));
  assert(!s.finishInternalChange(stamp(L"document-A", 2), false, true)); // partial failure
  assert(s.state() == State::Stale);
 }
 {
  NativeTerminologySession s;
  readyForApply(s);
  assert(s.beginInternalChange(stamp(L"document-A", 1)));
  assert(!s.finishInternalChange(stamp(L"document-A", 2), true, false)); // origin unknown
  assert(s.state() == State::Stale);
 }
 {
  NativeTerminologySession s;
  readyForApply(s);
  assert(s.beginInternalChange(stamp(L"document-A", 1)));
  assert(!s.finishInternalChange(stamp(L"document-A", 1), true, true)); // no revision proof
  assert(s.state() == State::Stale);
 }
 {
  NativeTerminologySession s;
  readyForApply(s);
  assert(s.beginInternalChange(stamp(L"document-A", 1)));
  assert(!s.finishApply(stamp(L"document-A", 1))); // unfinished edit
  assert(s.state() == State::Stale);
 }
 {
  NativeTerminologySession s;
  readyForApply(s);
  assert(!s.beginInternalChange(stamp(L"document-A", 2))); // external edit
  assert(s.state() == State::Stale);
 }
}
