# NCAA 2014-nx: the vertex inputs of chosen draws of a RenderDoc capture (names, formats, offsets, strides) and the first
# vertex's raw bytes of each stream. Run inside qrenderdoc, like rdc_state.py.
#   RDC_IN = capture, RDC_OUT = folder for inputs.txt, RDC_EVENTS = "e1,e2,..."
import os
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
EVENTS = {int(e) for e in os.environ.get("RDC_EVENTS", "").split(",") if e.strip()}
log = open(os.path.join(OUT, "inputs.txt"), "w")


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
        if a.eventId not in EVENTS:
            continue
        controller.SetFrameEvent(a.eventId, True)
        st = controller.GetPipelineState()
        vbs = st.GetVBuffers()
        say("event", a.eventId, "indices", a.numIndices, "baseVertex", a.baseVertex, "indexOffset", a.indexOffset)
        for v in st.GetVertexInputs():
            vb = vbs[v.vertexBuffer] if v.vertexBuffer < len(vbs) else None
            raw = ""
            if vb is not None and vb.resourceId != rd.ResourceId.Null() and vb.byteStride:
                data = controller.GetBufferData(vb.resourceId, vb.byteOffset + a.baseVertex * vb.byteStride + v.byteOffset,
                                                v.format.compByteWidth * v.format.compCount or 4)
                raw = bytes(data).hex()
            say("  ", v.name, v.format.Name(), "stream", v.vertexBuffer, "offset", v.byteOffset,
                "stride", vb.byteStride if vb is not None else "?", "used", v.used, "first", raw)
        ib = st.GetIBuffer()
        say("   index stride", ib.byteStride)
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
