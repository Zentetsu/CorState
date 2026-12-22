/*
 * File: report.c
 * Created Date: Tuesday, December 22nd 2026, 3:36:15 pm
 * Author: Zentetsu
 *
 * ----
 *
 * Last Modified: Tue Dec 22 2026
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

#include "report/report.h"

const CsErrorDetail* csGetError(const StateMachine* sm) { return &sm->m_error; }

void csSetReportHandler(StateMachine* sm, CsReportHandler handler, void* userData) {
    sm->m_reportHandler = handler;
    sm->m_reportData = userData;
}

void clearError(StateMachine* sm) {}

CsError reserveMessage(StateMachine* sm, size_t size) { return CS_ERR_NOT_IMPLEMENTED; }

CsError setError(StateMachine* sm, CsError code, int stateId, const char* format, ...) { return CS_ERR_NOT_IMPLEMENTED; }

void reportEvent(const StateMachine* sm, CsEventType type, int transitionId, int stateId) {}
