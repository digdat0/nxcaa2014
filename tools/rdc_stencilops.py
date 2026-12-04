# ncaa2014-nx: the stencil state of every draw and clear in a RDC_FIRST..RDC_LAST range of a D3D12 capture (run inside
# qrenderdoc, through rdc_run.ps1), for faults in stencil-masked drawing. stencilops.txt: event, index count, colour
# write mask, depth-stencil target, depth test/write, and the front face's stencil function, ref, masks and operations.
import os
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
FIRST = int(os.environ.get("RDC_FIRST", "0"))
LAST = int(os.environ.get("RDC_LAST", str(1 << 30)))
log = open(os.path.join(OUT, "stencilops.txt"), "w")


def say(*parts):
    log.write(" ".join(str(p) for p in parts) + "\n")
    log.flush()


def flatten(actions, out):
    for a in actions:
        out.append(a)
        flatten(a.children, out)
    return out


def short(v):
    return str(v).split(".")[-1]


try:
    cap = rd.OpenCaptureFile()
    if cap.OpenFile(IN, "", None) != rd.ResultCode.Succeeded:
        raise RuntimeError("open file")
    result = cap.OpenCapture(rd.ReplayOptions(), None)
    status, controller = result if isinstance(result, tuple) else (rd.ResultCode.Succeeded, result)
    sfile = controller.GetStructuredFile()
    for a in flatten(controller.GetRootActions(), []):
        if a.eventId < FIRST or a.eventId > LAST:
            continue
        if a.flags & rd.ActionFlags.Clear:
            args = []
            for ev in a.events:
                if ev.eventId == a.eventId and ev.chunkIndex < len(sfile.chunks):
                    chunk = sfile.chunks[ev.chunkIndex]
                    for i in range(chunk.NumChildren()):
                        c = chunk.GetChild(i)
                        if c.name in ("ClearFlags", "Depth", "Stencil", "NumRects"):
                            args.append("%s=%s" % (c.name, c.AsString() if c.type.basetype in (
                                rd.SDBasic.String, rd.SDBasic.Enum) else (c.AsFloat() if c.name == "Depth" else c.AsInt())))
            say("event", a.eventId, "CLEAR", a.GetName(sfile)[:90], " ".join(args))
            continue
        if not (a.flags & rd.ActionFlags.Drawcall):
            continue
        controller.SetFrameEvent(a.eventId, True)
        om = controller.GetD3D12PipelineState().outputMerger
        ds = om.depthStencilState
        blends = controller.GetPipelineState().GetColorBlends()
        line = "event %d idx %d mask %d ds %d" % (a.eventId, a.numIndices, blends[0].writeMask if len(blends) else -1,
                                                  int(a.depthOut))
        line += " depth %d/%d" % (ds.depthEnable, ds.depthWrites)
        if ds.stencilEnable:
            f = ds.frontFace
            line += " stencil %s ref %d cmp %02X wr %02X fail %s zfail %s pass %s" % (
                short(f.function), f.reference, f.compareMask, f.writeMask, short(f.failOperation),
                short(f.depthFailOperation), short(f.passOperation))
        else:
            line += " stencil off"
        say(line)
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
