#pragma once

// Bit (type - 1) identifies a rule. Never renumber persisted rule types.
#if defined(RESENDER_DISABLE_SWITCH_RULES) || defined(RESENDER_DISABLE_CALC_RULES) || defined(RESENDER_DISABLE_ADVANCED_RULES)
#define RESENDER_RESTRICTED_TYPES
#endif

static constexpr unsigned resenderRuleTypes =
    0x2f01U // transit, interrupts, diferent, ntc, tds, trim_mean
#ifndef RESENDER_DISABLE_SWITCH_RULES
    | 0x00daU // invert, triger, fade, case, morze
#endif
#ifndef RESENDER_DISABLE_CALC_RULES
    | 0x1024U // min_max, formula, average
#endif
#ifndef RESENDER_DISABLE_ADVANCED_RULES
    | 0xc000U // event, logic
#endif
    ;

static constexpr bool resenderSupportsType(unsigned type) {
  return type >= 1 && type <= 16 && (resenderRuleTypes & (1U << (type - 1)));
}
