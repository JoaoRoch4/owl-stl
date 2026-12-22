// SPDX-License-Identifier: BSD-3-Clause
// Clang's attributes that fit any code, as macros (the user, 2026-12-22:
// "Incluse adiciona no codigo os atributos do clang"). Empty for another
// compiler and for moc. The locks' own are in owl/async/threadsafety.h.
#ifndef OWL_ATTRIBUTES_H
#define OWL_ATTRIBUTES_H

/**
 * After a parameter: what the function returns, or the object it makes,
 * points into that argument. After a member function's parentheses (and its
 * const): into the object. Clang then warns when the result outlives it
 * (-Wdangling in one statement, -Wlifetime-safety, from 23 on, along a whole
 * function): a sink() of a Ring that is gone, a name from a temporary.
 */
#if defined(__clang__) && !defined(Q_MOC_RUN)
#define OWL_LIFETIMEBOUND [[clang::lifetimebound]]
#else
#define OWL_LIFETIMEBOUND
#endif

#endif  // OWL_ATTRIBUTES_H
