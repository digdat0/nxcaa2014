# ncaa2014-nx: where every draw's vertices land (run inside qrenderdoc, through rdc_run.ps1). RDC_FIRST/RDC_LAST are
# the event range. postvs.txt has one line per draw: event, index count, instances, vertex and pixel shader resource,
# counts of NaN, w <= 0 and in-view vertices, and the NDC box of the vertices with w > 0. For finding draws that are
# issued but land nowhere (wrong vertex shader constants).
import math
import os
import struct
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
FIRST = int(os.environ.get("RDC_FIRST", "0"))
LAST = int(os.environ.get("RDC_LAST", str(1 << 30)))
log = open(os.path.join(OUT, "postvs.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def flatten(actions, out):
    for a in actions:
        out.append(a)
        flatten(a.children, out)
    return out


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    for a in flatten(controller.GetRootActions(), []):
        if not (a.flags & rd.ActionFlags.Drawcall) or a.eventId < FIRST or a.eventId > LAST:
            continue
        controller.SetFrameEvent(a.eventId, True)
        state = controller.GetPipelineState()
        vs = int(state.GetShader(rd.ShaderStage.Vertex))
        ps = int(state.GetShader(rd.ShaderStage.Pixel))
        head = "event %d idx %d inst %d vs %d ps %d" % (a.eventId, a.numIndices, a.numInstances, vs, ps)
        mesh = controller.GetPostVSData(0, 0, rd.MeshDataStage.VSOut)
        if mesh.vertexResourceId == rd.ResourceId.Null() or not mesh.vertexByteStride:
            say(head, "no-postvs", mesh.status)
            continue
        stride = mesh.vertexByteStride
        data = controller.GetBufferData(mesh.vertexResourceId, mesh.vertexByteOffset, min(mesh.numIndices, 600) * stride)
        count = len(data) // stride
        nan = behind = seen = 0
        lo = [1e30] * 3
        hi = [-1e30] * 3
        for v in range(count):
            x, y, z, w = struct.unpack_from("4f", data, v * stride)
            if any(math.isnan(c) or math.isinf(c) for c in (x, y, z, w)):
                nan += 1
                continue
            if w <= 0:
                behind += 1
                continue
            ndc = (x / w, y / w, z / w)
            if abs(ndc[0]) <= 1 and abs(ndc[1]) <= 1 and 0 <= ndc[2] <= 1:
                seen += 1
            for i in range(3):
                lo[i] = min(lo[i], ndc[i])
                hi[i] = max(hi[i], ndc[i])
        say(head, "n %d nan %d behind %d seen %d" % (count, nan, behind, seen),
            "x %.3g..%.3g y %.3g..%.3g z %.5g..%.5g" % (lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]))
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
