# NCAA 2014-nx: for chosen draws of a RenderDoc capture, the screen box of the vertex shader's output positions and the
# vertex constants asked for. Run inside qrenderdoc, like rdc_state.py.
#   RDC_IN = capture, RDC_OUT = folder for screenbox.txt, RDC_EVENTS = "e1,e2,...", RDC_CONSTS = "152-160,180"
import os
import struct
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
EVENTS = {int(e) for e in os.environ.get("RDC_EVENTS", "").split(",") if e.strip()}
CONSTS = []
for part in os.environ.get("RDC_CONSTS", "").split(","):
    if part.strip():
        lo, _, hi = part.partition("-")
        CONSTS += range(int(lo), int(hi or lo) + 1)
log = open(os.path.join(OUT, "screenbox.txt"), "w")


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
        say("event", a.eventId, "indices", a.numIndices)
        mesh = controller.GetPostVSData(0, 0, rd.MeshDataStage.VSOut)
        vp = st.GetViewport(0)
        count = mesh.numIndices
        if mesh.indexResourceId != rd.ResourceId.Null() and mesh.indexByteStride:
            raw = bytes(controller.GetBufferData(mesh.indexResourceId, mesh.indexByteOffset, count * mesh.indexByteStride))
            kind = "<%d%s" % (count, "H" if mesh.indexByteStride == 2 else "I")
            idx = [i + mesh.baseVertex for i in struct.unpack(kind, raw)]
        else:
            idx = list(range(count))
        verts = bytes(controller.GetBufferData(mesh.vertexResourceId, mesh.vertexByteOffset,
                                               (max(idx) + 1) * mesh.vertexByteStride))
        xs, ys, zs, ws = [], [], [], []
        for i in sorted(set(idx)):
            x, y, z, w = struct.unpack_from("<4f", verts, i * mesh.vertexByteStride)
            if w == 0:
                continue
            xs.append(vp.x + (x / w * 0.5 + 0.5) * vp.width)
            ys.append(vp.y + (0.5 - y / w * 0.5) * vp.height)
            zs.append(z / w)
            ws.append(w)
        say("   vertices", len(xs), "screen x %.1f..%.1f y %.1f..%.1f" % (min(xs), max(xs), min(ys), max(ys)),
            "z %.6f..%.6f w %.3f..%.3f" % (min(zs), max(zs), min(ws), max(ws)))
        d3d = controller.GetD3D12PipelineState()
        if d3d is not None:
            r = d3d.rasterizer.state
            say("   raster cull", r.cullMode, "depthBias", r.depthBias, "slope", r.slopeScaledDepthBias, "clamp",
                r.depthBiasClamp, "depthClip", r.depthClip)
            ds = d3d.outputMerger.depthStencilState
            say("   depth test", ds.depthEnable, "write", ds.depthWrites, "func", ds.depthFunction, "stencil",
                ds.stencilEnable)
            say("   viewport depth", vp.minDepth, vp.maxDepth, "target", d3d.outputMerger.depthTarget.resource,
                d3d.outputMerger.depthTarget.format.Name())
        refl = st.GetShaderReflection(rd.ShaderStage.Vertex)
        for i, block in enumerate(refl.constantBlocks):
            d = st.GetConstantBlock(rd.ShaderStage.Vertex, i, 0).descriptor
            say("   block", i, block.name, "bind", block.fixedBindNumber, "bytes", d.byteSize)
            if "Float" in block.name and CONSTS:
                data = bytes(controller.GetBufferData(d.resource, d.byteOffset, 256 * 16))
                values = lambda n: struct.unpack_from("<4f", data, n * 16)
                for n in CONSTS:
                    say("      v[%d]" % n, "%.6g %.6g %.6g %.6g" % values(n))
                count154 = values(154)[0]
                if count154 > 0:
                    base = (int(count154) - 1) * 3
                    for n in range(base, base + 3):
                        say("      bone v[%d]" % n, "%.6g %.6g %.6g %.6g" % values(n))
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
