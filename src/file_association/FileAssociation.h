#pragma once

#include <QString>

namespace FileAssociation {

// All operations are scoped to the current user (HKCU) and only touch
// AcrobatX-specific registry keys plus the .pdf default value.
bool isRegisteredAsPdfHandler();
bool registerAsPdfHandler(const QString &executablePath);
void unregisterPdfHandler();

} // namespace FileAssociation
