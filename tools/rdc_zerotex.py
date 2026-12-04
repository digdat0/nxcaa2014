# NCAA 2014-nx: every texture the pixel shaders of a range of draws read, with how much of its level 0 is zero (run
# inside qrenderdoc; tools/rdc_run.ps1 sets the environment), to find textures nothing filled.
#   RDC_IN = capture, RDC_OUT = folder for zerotex.txt, RDC_EVENTS = "first,last" event ids (default: all)
# One line a texture: size, format, share of zero bytes in level 0, draws that read it, the first of them.
import os
import traceback

import renderdoc as rd

IN = os.environ.get("RDC_IN")
OUT = os.environ.get("RDC_OUT")
SPAN = [int(e) for e in os.environ.get("RDC_EVENTS", "").split(",") if e.strip()]
log = open(os.path.join(OUT, "zerotex.txt"), "w")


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
    textures = {int(t.resourceId): t for t in controller.GetTextures()}
    seen = {}
    for a in flatten(controller.GetRootActions(), []):
        if not (a.flags & rd.ActionFlags.Drawcall):
            continue
        if len(SPAN) == 2 and not SPAN[0] <= a.eventId <= SPAN[1]:
            continue
        controller.SetFrameEvent(a.eventId, False)
        for used in controller.GetPipelineState().GetReadOnlyResources(rd.ShaderStage.Pixel):
            rid = used.descriptor.resource
            key = int(rid)
            if key not in textures:
                continue
            if key not in seen:
                data = controller.GetTextureData(rid, rd.Subresource(0, 0, 0))
                seen[key] = [data.count(0) / max(len(data), 1), 0, a.eventId]
            seen[key][1] += 1
    say("textures", len(seen))
    for key, (zero, draws, first) in sorted(seen.items(), key=lambda kv: (-kv[1][0], kv[0])):
        t = textures[key]
        say("tex %d %dx%d %s zero %.3f draws %d first %d" % (key, t.width, t.height, t.format.Name(), zero, draws, first))
    controller.Shutdown()
    cap.Shutdown()
    say("done")
except Exception:
    say("ERROR", traceback.format_exc())
log.close()
os._exit(0)
