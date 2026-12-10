# nxcaa2014: the draws that would take a handed-over colour target (run inside qrenderdoc, through rdc_run.ps1).
# A colour target that was copied from (a resolve) and is drawn into again before a clear is what makes deko3d draw the
# resolve out. take.txt has one line per such first draw: topology, vertex count, write mask, blend, depth test,
# viewport and scissor against the target's size, and the NDC box of the vertices (does the rectangle cover it).
import os
import struct
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
log = open(os.path.join(OUT, "take.txt"), "w")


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
    textures = {t.resourceId: t for t in controller.GetTextures()}
    resolved = {}  # colour target -> event of the copy from it
    for a in flatten(controller.GetRootActions(), []):
        if a.flags & (rd.ActionFlags.Copy | rd.ActionFlags.Resolve):
            t = textures.get(a.copySource)
            if t:
                resolved[a.copySource] = a.eventId
            continue
        if a.flags & rd.ActionFlags.Clear:
            for o in a.outputs:
                resolved.pop(o, None)
            resolved.pop(a.copyDestination, None)
            continue
        if not (a.flags & rd.ActionFlags.Drawcall):
            continue
        hit = [(i, o) for i, o in enumerate(a.outputs) if o != rd.ResourceId.Null() and o in resolved]
        if not hit:
            continue
        controller.SetFrameEvent(a.eventId, True)
        state = controller.GetPipelineState()
        blends = state.GetColorBlends()
        for i, o in hit:
            t = textures.get(o)
            if t is None or t.format.compType == rd.CompType.Depth:
                resolved.pop(o)
                continue
            b = blends[i] if i < len(blends) else None
            mask = b.writeMask if b else 15
            if not mask:
                continue
            blend = "off"
            if b and b.enabled:
                blend = "%s,%s,%s/%s,%s,%s" % (b.colorBlend.source, b.colorBlend.destination, b.colorBlend.operation,
                                               b.alphaBlend.source, b.alphaBlend.destination, b.alphaBlend.operation)
            vp = state.GetViewport(0)
            sc = state.GetScissor(0)
            lo = [1e30, 1e30]
            hi = [-1e30, -1e30]
            verts = []
            mesh = controller.GetPostVSData(0, 0, rd.MeshDataStage.VSOut)
            if mesh.vertexResourceId != rd.ResourceId.Null() and mesh.vertexByteStride:
                stride = mesh.vertexByteStride
                data = controller.GetBufferData(mesh.vertexResourceId, mesh.vertexByteOffset,
                                                min(mesh.numIndices, 64) * stride)
                for v in range(len(data) // stride):
                    x, y, z, w = struct.unpack_from("4f", data, v * stride)
                    if w > 0:
                        p = (x / w, y / w)
                        if len(verts) < 6:
                            verts.append("(%.4g,%.4g)" % p)
                        for k in range(2):
                            lo[k] = min(lo[k], p[k])
                            hi[k] = max(hi[k], p[k])
            say("event", a.eventId, "copied at", resolved[o], "target", int(o), "%dx%d %s" % (t.width, t.height, t.format.Name()),
                "topo", state.GetPrimitiveTopology(), "idx", a.numIndices, "indexed", bool(a.flags & rd.ActionFlags.Indexed),
                "mask", mask, "blend", blend, "depth", int(a.depthOut != rd.ResourceId.Null()),
                "vp %g,%g %gx%g" % (vp.x, vp.y, vp.width, vp.height),
                "sc %d,%d %dx%d" % (sc.x, sc.y, sc.width, sc.height),
                "box x %.4g..%.4g y %.4g..%.4g" % (lo[0], hi[0], lo[1], hi[1]), " ".join(verts),
                "vs", int(state.GetShader(rd.ShaderStage.Vertex)), "ps", int(state.GetShader(rd.ShaderStage.Pixel)))
            resolved.pop(o)  # only the first draw after the copy
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
