#ifndef SAMET_RESULT_HPP
#define SAMET_RESULT_HPP

namespace samet::smt {

enum class Result {UNKNOWN, SAT, UNSAT, ERROR};

/** Result if a lightweight, partial check for conflict. Positive answer is definite, negative is not */
enum class PartialConflictCheckResult {CONFLICT_FOUND, CONFLICT_NOT_FOUND};

} // namespace

#endif // SAMET_RESULT_HPP
