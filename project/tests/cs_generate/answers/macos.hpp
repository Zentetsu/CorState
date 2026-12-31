/*
 * File: macos.hpp
 * Created Date: Friday, December 25th 2026, 2:10:32 pm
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

#ifndef ANSWER_MACOS_HPP
#define ANSWER_MACOS_HPP

/**
 * An action with the label of macOS, which Linux does not find.
 */
void answerAction() __asm__("_cs_action_answerAction");

/**
 * The evaluation of every transition, with the label of macOS too.
 * @return 1, always true.
 */
int answerEvaluation() __asm__("_cs_evaluation_answerEvaluation");

#endif /* ANSWER_MACOS_HPP */
