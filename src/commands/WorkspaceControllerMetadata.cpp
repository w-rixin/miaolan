#include "commands/WorkspaceController.h"

#include "commands/MetadataController.h"
#include "commands/PaneController.h"

namespace miaolan {
namespace commands {

void WorkspaceController::setMetadataController(MetadataController *metadata)
{
    m_metadata = metadata;
    for (PaneController *pane : m_panes) {
        if (pane) {
            pane->setMetadataController(metadata);
        }
    }
}

} // namespace commands
} // namespace miaolan
