#include "scene.h"

#include "WireStandardMesh.h"
#include "WireVertexBuffer.h"

using namespace Wire;

namespace BeatScene {

void UpdateEnvironment(Node *scene, Float elapsedTime) {
    if (!scene) return;
    Node *spinner = DynamicCast<Node>(scene->FindChild("Spinner"));
    if (!spinner) return;

    Matrix3F rotation(Vector3F::UNIT_Y, elapsedTime * 0.8F);
    spinner->Local.SetRotate(rotation);
}
}
