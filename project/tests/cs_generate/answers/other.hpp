/*
 * File: other.hpp
 * Created Date: Tuesday, December 22nd 2026, 5:08:14 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Thu Dec 31 2026
 * Modified By: Zentetsu
 *
 * ----
 *
 * Project: CorState
 * Copyright (c) 2026 Zentetsu
 *
 * ----
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 *
 * ----
 * HISTORY:
 * Date      	By	Comments
 * ----------	---	---------------------------------------------------------
 */

#ifndef ANSWER_OTHER_HPP
#define ANSWER_OTHER_HPP

#include <corstate/corstate.h>

/**
 * An action for the machine, written with the macro of an evaluation.
 * @return 1, always true.
 */
CS_EVALUATION(answerAction);

/**
 * The evaluation of every transition.
 * @return 1, always true.
 */
CS_EVALUATION(answerEvaluation);

#endif /* ANSWER_OTHER_HPP */
