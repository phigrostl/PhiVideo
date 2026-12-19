#include "Application.h"

namespace PhiVideo {
    void Application::RenderBack(Framebuffer* fb) const {
        fb->Clear();
        if (!m_UI.RenderBack) return;

        float x = 0, y = 0, w = 0, h = 0;

        if ((float)m_Info.chart.imageBlur->GetWidth() / (float)m_Width > (float)m_Info.chart.imageBlur->GetHeight() / (float)m_Height) {
            w = m_Height / (float)m_Info.chart.imageBlur->GetHeight() * m_Info.chart.imageBlur->GetWidth();
            h = m_Height;
        }
        else {
            w = m_Width;
            h = m_Width / (float)m_Info.chart.imageBlur->GetWidth() * m_Info.chart.imageBlur->GetHeight();
        }

        x = m_Width / 2.0f - w / 2.0f;
        y = m_Height / 2.0f - h / 2.0f;

        fb->DrawTexture(
            x, y,
            m_Info.chart.imageBlur,
            w, h
        );

        fb->FillRect(
            m_Width / 2.0f - m_Width / 2.0 * m_Info.size + 0.5f,
            m_Height / 2.0f - m_Height / 2.0f * m_Info.size + 0.5f,
            m_Width / 2.0f + m_Width / 2.0f * m_Info.size + 0.5f,
            m_Height / 2.0f + m_Height / 2.0f * m_Info.size + 0.5f,
            Vec4(0.0f, 0.0f, 0.0f, 0.2f)
        );

        fb->FillRect(0.0f, 0.0f, m_Width, m_Height, Vec4(0.0f, 0.0f, 0.0f, 0.3f));
    }

    static inline float ToScreenX(float x, int width, float size) {
        x *= (float)width;
        return (x - width / 2.0f) * size + width / 2.0f;
    }
    
    static inline float ToScreenY(float y, int height, float size) {
        y *= (float)height;
        return height - ((y - height / 2.0f) * size + height / 2.0f);
    }

    static Vec2 ToScreenPos(const Vec2& pos, int width, int height, float size) {
        return Vec2(ToScreenX(pos.X, width, size), ToScreenY(pos.Y, height, size));
    }

    static inline void ApplyScreenTransform(EventsValue& ev, int width, int height, float size) {
        ev.x = ToScreenX(ev.x, width, size);
        ev.y = ToScreenY(ev.y, height, size);
    }

    void Application::RenderPrepare(
        float t,
        std::vector<EventsValue>& evs, std::vector<EventsValue>& evso, std::vector<float>& beats, std::vector<float>& fps,
        std::vector<float>& sins, std::vector<float>& coss, std::vector<BlockArea>& blockAreas, int& combo
    ) {
        combo = 0;
        const int numJudgeLines = (int)(m_Info.chart.data.judgeLines.size());
        for (size_t i = 0; i < numJudgeLines; i++) {
            JudgeLine line = m_Info.chart.data.judgeLines[i];
            EventsValue ev = line.getState(t, m_Info.chart.data.offset);
            evso.push_back(ev);

            const float beatt = line.sec2beat(t, m_Info.chart.data.offset);
            const float lineFp = line.getFp(beatt);
            const float evRotateRad = ev.rotate * PI_OVER_180;
            const float sinEvRotate = sin(evRotateRad);
            const float cosEvRotate = cos(evRotateRad);

            ApplyScreenTransform(ev, m_Width, m_Height, m_Info.size);
            evs.push_back(ev);
            beats.push_back(beatt);
            fps.push_back(lineFp);
            sins.push_back(sinEvRotate);
            coss.push_back(cosEvRotate);

            for (const auto& note : line.notes) {
                if (note.secTime <= t && !note.isHold) combo++;
                else if (note.secHoldEndTime <= t && note.isHold) combo++;
            }
        }

        for (const auto& blockArea : m_Info.chart.data.blockAreas) {
            if (t >= blockArea.appearTime && t < blockArea.disappearTime) {
                BlockArea ba;
                Vec2 bcenter = 0.5f * Vec2(blockArea.topRightPercentage + blockArea.bottomLeftPercentage);
                Vec2 bpos = ToScreenPos(bcenter, m_Width, m_Height, m_Info.size);
                Vec2 bsize = Vec2(abs(blockArea.topRightPercentage.X - blockArea.bottomLeftPercentage.X), abs(blockArea.topRightPercentage.Y - blockArea.bottomLeftPercentage.Y));
                Vec2 scale = Vec2(1.0f, 1.0f);
                Vec2 lastScale = blockArea.scaleEvents.empty() ? Vec2(1.0f, 1.0f) : blockArea.scaleEvents[0].scale;
                for (int i = 0; i < blockArea.scaleEvents.size(); i++) {
                    auto& e1 = blockArea.scaleEvents[i];
                    if (t < e1.time) break;
                    Vec2 bscale = Vec2(1.0f, 1.0f);
                    Vec2 bascale = bcenter;
                    if (t >= e1.time) {
                        if (i == blockArea.scaleEvents.size() - 1) {
                            scale = e1.scale;
                            bscale = e1.scale;
                        }
                        else {
                            auto& e2 = blockArea.scaleEvents[i + 1];
                            if (t >= e2.time) bscale = e2.scale;
                            else {
                                float p = (t - e1.time) / (e2.time - e1.time);
                                Vec2 ep = Vec2(
                                    ease(p, 0.0f, 1.0f, 0.0f, 1.0f, e1.easeTypeX),
                                    ease(p, 0.0f, 1.0f, 0.0f, 1.0f, e1.easeTypeY)
                                );
                                bscale = e1.scale * (Vec2(1.0f, 1.0f) - ep) + e2.scale * ep;
                                scale = bscale;
                            }
                        }
                        bascale = e1.anchor;
                        Vec2 l = Vec2(
                            abs(lastScale.X) > 1e-6 ? (bscale.X - lastScale.X) / lastScale.X : 0.0f,
                            abs(lastScale.Y) > 1e-6 ? (bscale.Y - lastScale.Y) / lastScale.Y : 0.0f
                        );
                        bpos = bpos + (bpos - ToScreenPos(bascale, m_Width, m_Height, m_Info.size)) * l;
                        lastScale = bscale;
                    }
                }

                float r = 0.0f;
                float lastr = blockArea.rotateEvents.empty() ? 0.0f : blockArea.rotateEvents[0].rotation;
                for (int i = 0; i < blockArea.rotateEvents.size(); i++) {
                    auto& e1 = blockArea.rotateEvents[i];
                    if (t < e1.time) break;
                    float br = 0.0f;
                    Vec2 bar = bcenter;
                    if (t >= e1.time) {
                        if (i == blockArea.rotateEvents.size() - 1) {
                            r = e1.rotation;
                            br = r;
                        }
                        else {
                            auto& e2 = blockArea.rotateEvents[i + 1];
                            if (t >= e2.time) br = e2.rotation;
                            else {
                                float p = (t - e1.time) / (e2.time - e1.time);
                                float ep = ease(p, 0.0f, 1.0f, 0.0f, 1.0f, e1.easeType);
                                br = e1.rotation * (1.0f - ep) + e2.rotation * ep;
                                r = br;
                            }
                        }
                    }
                    bar = e1.anchor;
                    float rad = (br - lastr) * PI_OVER_180;
                    float c = cos(rad), s = sin(rad);
                    Vec2 rd = bpos - ToScreenPos(bar, m_Width, m_Height, m_Info.size);
                    bpos = bpos + Vec2(rd.X * c + rd.Y * s - rd.X, -rd.X * s + rd.Y * c - rd.Y);
                    lastr = br;
                }

                Vec2 bm = bcenter;
                for (int i = 0; i < blockArea.moveEvents.size(); i++) {
                    auto& e1 = blockArea.moveEvents[i];
                    if (t >= e1.time) {
                        if (i == blockArea.moveEvents.size() - 1) bm = e1.endPosition;
                        else {
                            auto& e2 = blockArea.moveEvents[i + 1];
                            if (t >= e2.time) continue;
                            else {
                                float p = (t - e1.time) / (e2.time - e1.time);
                                Vec2 ep = Vec2(
                                    ease(p, 0.0f, 1.0f, 0.0f, 1.0f, e1.easeTypeX),
                                    ease(p, 0.0f, 1.0f, 0.0f, 1.0f, e1.easeTypeY)
                                );
                                bm = e1.endPosition * (Vec2(1.0f, 1.0f) - ep) + e2.endPosition * ep;
                            }
                        }
                    }
                }

                Vec2 md = bm - bcenter;
                bpos = bpos + ToScreenPos(md, m_Width, m_Height, m_Info.size) - Vec2((0.5f - 0.5f * m_Info.size) * m_Width, (0.5f + 0.5f * m_Info.size) * m_Height);

                ba.pos = bpos;
                ba.size = m_Info.size * bsize * Vec2(scale.X * m_Width, scale.Y * m_Height);
                ba.rotation = r;
                ba.isEnabled = (t >= blockArea.enableTime && t < blockArea.disableTime);
                if (ba.isEnabled) ba.enableProgress = 1.0f;
                else if (t < blockArea.enableTime) ba.enableProgress = (t - blockArea.appearTime) / (blockArea.enableTime - blockArea.appearTime);
                else if (t >= blockArea.disableTime) ba.enableProgress = (blockArea.disappearTime - t) / (blockArea.disappearTime - blockArea.disableTime);

                if (t >= blockArea.enableTime - 0.5f && t < blockArea.enableTime) ba.warningProgress = (t - (blockArea.enableTime - 0.5f)) / 0.5f + 2.0f;
                else if (t >= blockArea.enableTime - 0.5f && t < blockArea.disableTime) ba.warningProgress = 3.0f;
                else if (t >= blockArea.appearTime + 0.5f || t >= blockArea.disableTime) ba.warningProgress = 1.0f;
                else ba.warningProgress = (t - blockArea.appearTime) / 0.5f;

                if (t < blockArea.appearTime + 0.5f) ba.appearProgress = (t - blockArea.appearTime) / 0.5f;
                else ba.appearProgress = 1.0f;
                ba.isSubtract = blockArea.isSubtract;
                blockAreas.push_back(ba);
            }
        }
        std::sort(blockAreas.begin(), blockAreas.end(), [](const BlockArea& a, const BlockArea& b) {
            if (a.isEnabled != b.isEnabled) return a.isEnabled > b.isEnabled;
            else return a.isSubtract < b.isSubtract;
            });
    }

    void Application::RenderJudgeLines(
        float t, Framebuffer* fb,
        std::vector<float>& beats, std::vector<EventsValue>& evs, std::vector<float>& fps,
        std::vector<float>& sins, std::vector<float>& coss
    ) {
        const size_t numJudgeLines = (m_Info.chart.data.judgeLines.size());
        for (size_t i = 0; i < numJudgeLines; i++) {
            JudgeLine line = m_Info.chart.data.judgeLines[i];
            EventsValue ev = evs[i];

            float r = m_Height * LINEH * m_Info.size;
            Vec2 linePos[2] = {
                Vec2(ev.x + r * coss[i], ev.y - r * sins[i]),
                Vec2(ev.x - r * coss[i], ev.y + r * sins[i])
            };

            fb->DrawLine(
                linePos[0].X, linePos[0].Y + 0.5f,
                linePos[1].X, linePos[1].Y + 0.5f,
                m_Height * LINEW * m_Info.size + 0.5f,
                Vec4(PCOLOR, Max(DEBUG ? ev.alpha * 0.8f + 0.2f : ev.alpha, 0.0f))
            );

            const float sinEvRotate = sins[i];
            const float cosEvRotate = coss[i];

            if (DEBUG) {
                char speedBuf[32];
                sprintf(speedBuf, "%.2f", ev.speed);

                std::string lineStr = "[" + std::to_string(i) + "]" + speedBuf;

                float offsetH = m_Width * (0.004f * m_Info.size + 0.0055f);
                fb->DrawRotatedTextTTF(
                    ev.x + sinEvRotate * offsetH,
                    ev.y + cosEvRotate * offsetH,
                    lineStr,
                    Vec4(PCOLOR, Max(DEBUG ? ev.alpha * 0.8f + 0.2f : ev.alpha, 0.0f)),
                    m_Width * 0.01f, ev.rotate
                );
            }
        }
    }

    void Application::RenderHoldNotes(
        float t, Framebuffer* fb,
        const std::vector<float>& beats,
        const std::vector<EventsValue>& evs, const std::vector<float>& fps,
        const std::vector<float>& sins, const std::vector<float>& coss, float viewFp
    ) {
        const size_t numJudgeLines = evs.size();
        for (size_t i = 0; i < numJudgeLines; i++) {
            EventsValue ev = evs[i];
            const float beatt = beats[i];
            const float lineFp = fps[i];
            const float sinEvRotate = sins[i];
            const float cosEvRotate = coss[i];
            JudgeLine& line = m_Info.chart.data.judgeLines[i];

            const auto& notes = line.notes;
            const size_t notesCount = notes.size();

            for (size_t j = 0; j < notesCount; j++) {
                const Note& note = notes[j];

                bool clicked = note.secTime <= t;
                if (!note.isHold) continue;
                if (note.secHoldEndTime <= t) {
                    continue;
                }

                float noteFp = (note.floorPosition - lineFp)
                    * PGRH * (PGRBEAT / line.bpm)
                    * m_Height * m_Info.size;

                const bool isVisible = (DEBUG ? noteFp : noteFp) <= viewFp;
                if (!isVisible) continue;

                bool isHide = noteFp < 0 && !clicked;
                if (isHide && !DEBUG) continue;

                const bool drawHead = !clicked;
                Texture* noteHeadImg = m_Info.noteHeadImgs[note.type - 1][note.morebets];

                float thisNoteWidth = NOTE_SIZE * m_Info.size;
                if (note.morebets) {
                    const float widthRatio = (float)m_Info.noteHeadImgs[note.type - 1][1]->GetWidth()
                        / (float)m_Info.noteHeadImgs[note.type - 1][0]->GetWidth();
                    thisNoteWidth *= widthRatio;
                }

                const float headImgWidth = (float)noteHeadImg->GetWidth();
                const float headImgHeight = (float)noteHeadImg->GetHeight();
                const float drawHeadHeight = thisNoteWidth * m_Width / headImgWidth * headImgHeight;
                const float posX = note.positionX * PGRW * m_Width * m_Info.size;

                const float noteDrawRotate = ev.rotate - (note.isAbove ? 0.0f : 180.0f);
                float flip = note.isAbove ? 1.f : -1.f;
                float cosDrawRad = flip * cosEvRotate;
                float sinDrawRad = flip * sinEvRotate;

                const float noteAtlineX = ev.x + posX * cosEvRotate;
                const float noteAtlineY = ev.y - posX * sinEvRotate;

                float headX = noteAtlineX - noteFp * sinDrawRad;
                float headY = noteAtlineY - noteFp * cosDrawRad;

                const float texScale = thisNoteWidth * m_Width / headImgWidth;

                Texture* noteBodyImg = m_Info.holdBodyImgs[note.morebets];
                Texture* noteTailImg = m_Info.holdTailImgs[note.morebets];

                const float noteTillHeight = thisNoteWidth * m_Width / noteTailImg->GetWidth() * noteTailImg->GetHeight();
                float noteHeadHeight = thisNoteWidth * m_Width / headImgWidth * headImgHeight;

                const float holdProgress = clicked ?
                    (1.0f - (t - note.secTime) / (note.secHoldEndTime - note.secTime)) : 1.0f;
                const float Hl = note.holdLength * m_Info.size * m_Height * holdProgress;

                const float noteBodyHeight = Max(Hl, 0.0f);

                if (Hl < 0.0f) {
                    if (!DEBUG)continue;
                    else isHide = true;
                }

                if (note.holdLength == 0.0f) {
                    if (!DEBUG) continue;
                    else isHide = true;
                }

                if (!drawHead) {
                    noteHeadHeight = 0.0f;
                    noteFp = 0.0f;
                }

                const Texture* textures[3] = { noteHeadImg, noteBodyImg, noteTailImg };
                const float heights[3] = { noteHeadHeight, noteBodyHeight, noteTillHeight };

                float drawX = 0.0f;
                float drawY = 0.0f;

                if (drawHead) {
                    drawX = headX + cosDrawRad * headImgWidth * texScale / 2.0f
                        + drawHeadHeight * sinDrawRad;
                    drawY = headY - sinDrawRad * headImgWidth * texScale / 2.0f
                        + drawHeadHeight * cosDrawRad;
                } else {
                    drawX = noteAtlineX + cosDrawRad * headImgWidth * texScale / 2.0f;
                    drawY = noteAtlineY - sinDrawRad * headImgWidth * texScale / 2.0f;
                }

                fb->DrawTexture(
                    drawX,
                    drawY,
                    textures,
                    thisNoteWidth * m_Width, heights,
                    noteDrawRotate + 180.0f, isHide ? 0.5f : 1.0f
                );

                if (DEBUG) {
                    EventsValue nev = line.getState(Max(t, note.secTime), m_Info.chart.data.offset);

                    char speedBuf[32];
                    if (note.speed != nev.speed && clicked) {
                        sprintf(speedBuf, "%.2f : ", note.speed / nev.speed);
                    } else speedBuf[0] = 0;

                    std::string noteStr =
                        "[" + std::to_string(i)
                        + "]" + speedBuf
                        + std::to_string((int)(note.time + 0.5f));

                    noteStr += " / " + std::to_string((int)(note.time + note.holdTime + 0.5f));

                    const float debugX = (!drawHead ? noteAtlineX : headX)
                        + sinDrawRad * (m_Width * (0.005f * m_Info.size + 0.005f));
                    const float debugY = (!drawHead ? noteAtlineY : headY)
                        + cosDrawRad * (m_Width * (0.005f * m_Info.size + 0.005f));

                    fb->DrawRotatedTextTTF(
                        debugX,
                        debugY,
                        noteStr, Vec4(1.0f, isHide ? 0.25f : 0.5f),
                        m_Width * 0.0066f, noteDrawRotate
                    );
                }
            }
        }
    }

    void Application::RenderTapNotes(
        float t, Framebuffer* fb,
        const std::vector<float>& beats,
        const std::vector<EventsValue>& evs, const std::vector<float>& fps,
        const std::vector<float>& sins, const std::vector<float>& coss, float viewFp
    ) {

        const size_t numJudgeLines = evs.size();
        for (size_t i = 0; i < numJudgeLines; i++) {
            EventsValue ev = evs[i];
            const float beatt = beats[i];
            const float lineFp = fps[i];
            const float sinEvRotate = sins[i];
            const float cosEvRotate = coss[i];
            JudgeLine& line = m_Info.chart.data.judgeLines[i];

            const auto& notes = line.notes;
            const size_t notesCount = notes.size();

            for (size_t j = 0; j < notesCount; j++) {
                const Note& note = notes[j];

                if (note.isHold) continue;

                if (note.secTime <= t) {
                    continue;
                }

                float noteFp = (note.floorPosition - lineFp) * PGRH * (PGRBEAT / line.bpm)
                    * m_Height * m_Info.size * note.speed;

                const bool isVisible = (DEBUG ? noteFp : noteFp) <= viewFp;
                if (!isVisible) continue;

                const bool isHide = noteFp < 0 && note.secTime > t;
                if (isHide && !DEBUG) continue;

                const bool drawHead = true;
                Texture* noteHeadImg = m_Info.noteHeadImgs[note.type - 1][note.morebets];

                float thisNoteWidth = NOTE_SIZE * m_Info.size;
                if (note.morebets) {
                    const float widthRatio = (float)m_Info.noteHeadImgs[note.type - 1][1]->GetWidth()
                        / (float)m_Info.noteHeadImgs[note.type - 1][0]->GetWidth();
                    thisNoteWidth *= widthRatio;
                }

                const float headImgWidth = (float)noteHeadImg->GetWidth();
                const float headImgHeight = (float)noteHeadImg->GetHeight();

                const float posX = note.positionX * PGRW * m_Width * m_Info.size;
                const float noteAtlineX = ev.x + posX * cosEvRotate;
                const float noteAtlineY = ev.y - posX * sinEvRotate;

                const float noteDrawRotate = ev.rotate - (note.isAbove ? 0.0f : 180.0f);
                float flip = note.isAbove ? 1.f : -1.f;
                float cosDrawRad = flip * cosEvRotate;
                float sinDrawRad = flip * sinEvRotate;

                const float l2nRotate = ev.rotate - (note.isAbove ? -90.0f : 90.0f);
                const float l2nRotateRad = l2nRotate * PI_OVER_180;
                const float cosL2n = flip * -sinEvRotate;
                const float sinL2n = flip * -cosEvRotate;

                const float headX = noteAtlineX + noteFp * cosL2n;
                const float headY = noteAtlineY + noteFp * sinL2n;

                const float drawWidth = thisNoteWidth * m_Width / headImgWidth;
                const float offsetX = drawWidth * headImgWidth / 2.0f * cosDrawRad
                    + drawWidth * headImgHeight / 2.0f * sinDrawRad;
                const float offsetY = drawWidth * headImgHeight / 2.0f * cosDrawRad
                    - drawWidth * headImgWidth / 2.0f * sinDrawRad;

                const float drawX = headX - offsetX;
                const float drawY = headY - offsetY;

                if (drawHead) {
                    fb->DrawTexture(
                        drawX,
                        drawY,
                        noteHeadImg,
                        thisNoteWidth * m_Width,
                        -1,
                        noteDrawRotate,
                        isHide ? 0.5f : 1.0f
                    );
                }

                if (DEBUG && drawHead) {
                    char speedBuf[32];
                    if (note.speed != 1.0f) sprintf(speedBuf, "%.2f : ", note.speed);
                    else speedBuf[0] = 0;

                    std::string noteStr =
                        "[" + std::to_string(i) +
                        "]" + speedBuf +
                        std::to_string((int)(note.time + 0.5f));

                    if (!note.isAbove) noteStr += " (Below)";

                    const float debugX = headX
                        + sinDrawRad * (m_Width * (0.005f * m_Info.size + 0.005f));
                    const float debugY = headY
                        + cosDrawRad * (m_Width * (0.005f * m_Info.size + 0.005f));

                    fb->DrawRotatedTextTTF(
                        debugX,
                        debugY,
                        noteStr, Vec4(1.0f, isHide ? 0.25f : 0.5f),
                        m_Width * 0.0066f, noteDrawRotate
                    );
                }
            }
        }
    }

    void DrawRect(float* buffer, int width, int height, Vec2 pos, Vec2 size, float rotation, std::function<float(float)> num) {
        size = Vec2(abs(size.X), abs(size.Y));

        const float halfW = size.X * 0.5f;
        const float halfH = size.Y * 0.5f;

        const float rad = -rotation * PI_OVER_180;
        const float cosA = cosf(rad);
        const float sinA = sinf(rad);

        float minXf = FLT_MAX, minYf = FLT_MAX, maxXf = -FLT_MAX, maxYf = -FLT_MAX;
        float corners[4][2] = {
            { -halfW, -halfH },
            {  halfW, -halfH },
            { -halfW,  halfH },
            {  halfW,  halfH }
        };
        for (int i = 0; i < 4; ++i) {
            float rx = corners[i][0] * cosA - corners[i][1] * sinA + pos.X;
            float ry = corners[i][0] * sinA + corners[i][1] * cosA + pos.Y;
            minXf = Min(minXf, rx);
            minYf = Min(minYf, ry);
            maxXf = Max(maxXf, rx);
            maxYf = Max(maxYf, ry);
        }

        int minX = (int)floorf(minXf);
        int maxX = (int)ceilf(maxXf);
        int minY = (int)floorf(minYf);
        int maxY = (int)ceilf(maxYf);

        if (minX > width - 1 || maxX < 0 || minY > height - 1 || maxY < 0) return;

        minX = Max(minX, 0);
        maxX = Min(maxX, width - 1);
        minY = Max(minY, 0);
        maxY = Min(maxY, height - 1);

        for (int py = minY; py <= maxY; ++py) {
            for (int px = minX; px <= maxX; ++px) {
                const float sx = (float)px + 0.5f - pos.X;
                const float sy = (float)py + 0.5f - pos.Y;
                const float localX = sx * cosA + sy * sinA;
                const float localY = -sx * sinA + sy * cosA;
                if (fabsf(localX) <= halfW && fabsf(localY) <= halfH) {
                    int idx = py * width + px;
                    buffer[idx] = num(buffer[idx]);
                }
            }
        }
    }

    void Application::RenderEffects(float t, Framebuffer* fb, const std::vector<BlockArea>& blockAreas, float noteW, float size) {
        float effectDur = 0.5f;
        const auto& hitFxImgs = m_Info.hitFxImgs;
        size_t effectCount = m_Info.chart.data.clickEffectCollection.size();
        size_t hitFxImgsCount = hitFxImgs.size();
        for (size_t effectIdx = 0; effectIdx < effectCount; effectIdx++) {
            const HitFx& nm = m_Info.chart.data.clickEffectCollection[effectIdx];

            JudgeLine& line = m_Info.chart.data.judgeLines[nm.note.line];
            float secnt = line.beat2sec(nm.time, m_Info.chart.data.offset);

            if (secnt > t) break;
            if (secnt + effectDur < t) continue;

            float p = (t - secnt) / effectDur;
            float alpha = 1.0f - p;

            size_t imgIndex = (size_t)(Max(
                0.0f,
                Min((float)(hitFxImgsCount - 1), floor(p * hitFxImgsCount))
            ));
            Texture* img = hitFxImgs[imgIndex];
            float effectWidth = noteW * 1.375f * 1.12f;
            float effectHeight = effectWidth * img->GetHeight() / img->GetWidth();

            EventsValue ev = line.getState(nm.time, m_Info.chart.data.offset, true);
            ApplyScreenTransform(ev, m_Width, m_Height, size);

            float posX = ev.x;
            float posY = ev.y;
            float rotRad = ev.rotate * PI_OVER_180;
            float cosRot = cos(rotRad);
            float sinRot = sin(rotRad);
            float offsetX = nm.note.positionX * PGRW * m_Width * size;

            float finalX = posX + offsetX * cosRot;
            float finalY = posY - offsetX * sinRot;

            fb->DrawTexture(
                finalX - effectWidth * 0.5f,
                finalY - effectHeight * 0.5f,
                img, (int)effectWidth
            );

            for (int parIdx = 0; parIdx < m_UI.ParticleNum; parIdx++) {
                const Vec3& parItem = nm.particles.pars[parIdx];

                float s = m_Width / 4040.0f * 3.0f;

                float parRad = parItem.X * PI_OVER_180;
                float cosParRad = cos(parRad);
                float sinParRad = sin(parRad);

                float parCenterX = parItem.Z * s * cosParRad * size;
                float parCenterY = parItem.Z * s * sinParRad * size;
                float scaledParSize = parItem.Y * p * size;

                float pScaledCenterX = parCenterX * (9.0f * p / (8.0f * p + 1.0f));
                float pScaledCenterY = parCenterY * (9.0f * p / (8.0f * p + 1.0f));
                float x1 = pScaledCenterX + finalX;
                float y1 = pScaledCenterY + finalY;

                fb->FillSizeRect(
                    x1, y1,
                    parItem.Y * size * s,parItem.Y * size * s,
                    Vec4(PCOLOR, alpha)
                );
            }
        }

        if (blockAreas.size() > 0) {
            if (DEBUG) {
                for (const auto& ba : blockAreas) {
                    if (!ba.isEnabled) {
                        fb->DrawRect(
                            ba.pos, ba.size, ba.rotation,
                            Vec4(HSV2RGB(Vec3((1.0f - ba.enableProgress) / 3.0f, ((ba.warningProgress >= 2.0f) ? (0.25 * abs(6 * fmod(ba.warningProgress, 1.0f / 3.0f) - 1.0f) + 0.25f) : 1.0f), 1.0f)), ba.appearProgress * 0.25f)
                        );
                    }
                }

                float* blockNum = new float[m_Width * m_Height];
                memset(blockNum, 0, sizeof(float) * m_Width * m_Height);
                for (const auto& ba : blockAreas) {
                    if (ba.isEnabled && !ba.isSubtract) {
                        DrawRect(
                            blockNum, m_Width, m_Height,
                            ba.pos, ba.size, ba.rotation, [](float a) {return a + 1.0f; }
                        );
                    }
                    else if (ba.isSubtract && ba.isEnabled) {
                        DrawRect(
                            blockNum, m_Width, m_Height,
                            ba.pos, ba.size, ba.rotation, [](float a) {return (a == 0.0f) ? 1.0f : (-a + (a > 0.0f ? -1.0f : 1.0f)); }
                        );
                    }
                }

                for (int j = 0; j < m_Height; j++) {
                    for (int i = 0; i < m_Width; i++) {
                        int idx = j * m_Width + i;
                        if (blockNum[idx] > 0) {
                            fb->SetColor(i, j, Vec4(1.0f, 0.0f, 0.0f, 0.75f - pow(0.75f, blockNum[idx]) * 0.75f));
                        }
                        else if (blockNum[idx] < 0) {
                            fb->SetColor(i, j, Vec4(0.0f, 0.0f, 1.0f, 0.75f - pow(0.75f, -blockNum[idx]) * 0.75f));
                        }
                    }
                }
                delete[] blockNum;
            }
            else {
                float* blockNum = new float[m_Width * m_Height];
                memset(blockNum, 0, sizeof(float)* m_Width* m_Height);
                for (const auto& ba : blockAreas) {
                    if (!ba.isEnabled && ba.appearProgress == 1.0f) {
                        float warningProgress = ba.warningProgress;
                        DrawRect(
                            blockNum, m_Width, m_Height,
                            ba.pos, ba.size, ba.rotation,
                            [warningProgress](float a) {return Max(a, warningProgress); }
                        );
                    }
                }

                for (int j = 0; j < m_Height; j++) {
                    for (int i = 0; i < m_Width; i++) {
                        int idx = j * m_Width + i;
                        float a = blockNum[idx];
                        if (a > 0.0f) {
                            float l = 0.0f;
                            if (a < 3.0f) l = (0.25 * abs(6 * fmod(a, 1.0f / 3.0f) - 1.0f) + 0.25f);
                            fb->SetColor(i, j, Vec4(1.0f, l, l, 0.5f));
                        }
                    }
                }
                for (const auto& ba : blockAreas) {
                    if (!ba.isEnabled && ba.appearProgress < 1.0f) {
                        fb->DrawRect(
                            ba.pos, ba.size, ba.rotation,
                            Vec4(1.0f, 0.4f, 0.4f, ba.appearProgress * 0.5f)
                        );
                    }
                }
                delete[] blockNum;

                blockNum = new float[m_Width * m_Height];
                memset(blockNum, 0, sizeof(int)* m_Width* m_Height);
                for (const auto& ba : blockAreas) {
                    if (ba.isEnabled && !ba.isSubtract) {
                        DrawRect(
                            blockNum, m_Width, m_Height,
                            ba.pos, ba.size, ba.rotation, [](float a) {return 1.0f; }
                        );
                    }
                    else if (ba.isSubtract && ba.isEnabled) {
                        DrawRect(
                            blockNum, m_Width, m_Height,
                            ba.pos, ba.size, ba.rotation, [](float a) {return (a == 0.0f) ? 1.0f : -a; }
                        );
                    }
                }

                for (int j = 0; j < m_Height; j++) {
                    for (int i = 0; i < m_Width; i++) {
                        int idx = j * m_Width + i;
                        if (blockNum[idx] > 0) {
                            fb->SetColor(i, j, Vec4(1.0f, 0.0f, 0.0f, 0.5f));
                        }
                    }
                }
                delete[] blockNum;
            }
        }
    }

    void Application::RenderUI(float t, Framebuffer* fb, int combo, float size) const {
        float progressWidth = m_Width * (Min(t, m_Info.chart.data.time) / m_Info.chart.data.time);
        float barHeight = m_Height * 12.0f / 1080.0f;

        fb->FillRect(0.0f, 0.0f, progressWidth, barHeight, Vec4(0.45f, DEBUG ? 0.75f : 1.0f));
        fb->FillRect(
            progressWidth, 0.0f,
            progressWidth, barHeight,
            Vec4(1.0f, DEBUG ? 0.75f : 1.0f)
        );

        float comboIndicatorX1 = m_Width * 36.0f / 1920.0f;
        float comboIndicatorX2 = m_Width * 46.0f / 1920.0f;
        float comboIndicatorX3 = m_Width * 57.0f / 1920.0f;
        float comboIndicatorX4 = m_Width * 67.0f / 1920.0f;
        float comboIndicatorY1 = m_Height * 39.0f / 1080.0f;
        float comboIndicatorY2 = m_Height * 76.0f / 1080.0f;

        fb->FillRect(
            comboIndicatorX1, comboIndicatorY1, comboIndicatorX2, comboIndicatorY2,
            Vec4(1.0f, DEBUG ? 0.75f : 1.0f)
        );
        fb->FillRect(
            comboIndicatorX3, comboIndicatorY1, comboIndicatorX4, comboIndicatorY2,
            Vec4(1.0f, DEBUG ? 0.75f : 1.0f)
        );

        if (combo >= 3) {
            fb->DrawTextTTF(
                m_Width * 0.5f,
                m_Height * 10.0f / 1080.0f,
                std::to_string(combo),
                Vec4(1.0f, DEBUG ? 0.75f : 1.0f),
                (m_Width * 76.0f / 1920.0f),
                0.5f, 0.0f
            );

            fb->DrawTextTTF(
                m_Width * 0.5f,
                m_Height * 94.0f / 1080.0f,
                m_UI.combo,
                Vec4(1.0f, DEBUG ? 0.75f : 1.0f),
                (m_Width * 26.0f / 1920.0f),
                0.5f, 0.5f
            );
        }

        float score = m_Info.chart.data.noteCount == 0 ?
            1000000.0f :
            (float)combo / m_Info.chart.data.noteCount * 1000000.0f + 0.5f;
        char scoreStr[10];
        sprintf(scoreStr, "%07d", (int)score);

        fb->DrawTextTTF(
            m_Width * 1881.0f / 1920.0f,
            m_Height * 27.0f / 1080.0f,
            scoreStr,
            Vec4(1.0f, DEBUG ? 0.75f : 1.0f),
            m_Width * 56.0f / 1920.0f,
            1.0f
        );
    }

    void Application::RenderMainInfo(float t, Framebuffer* fb) const {
        float textWidth, textHeight;
        float baseFontSize = m_Width * 39.0f / 1920.0f;

        fb->GetTextSize(m_Info.chart.info.name, baseFontSize, &textWidth, &textHeight);

        float songNameX = m_Width * 45.0f / 1920.0f;
        float levelX = m_Width * 1876.0f / 1920.0f;
        float baseY = m_Height * 1010.0f / 1080.0f;

        if (textWidth <= m_Width * 0.5f) {
            fb->DrawTextTTF(
                songNameX,
                baseY,
                m_Info.chart.info.name,
                Vec4(1.0f, DEBUG ? 0.75f : 1.0f),
                baseFontSize
            );

            fb->DrawTextTTF(
                levelX,
                baseY,
                m_Info.chart.info.level,
                Vec4(1.0f, DEBUG ? 0.75f : 1.0f),
                baseFontSize,
                1.0f
            );
        } else {
            float scaledFontSize = baseFontSize * (m_Width * 0.5f / textWidth);
            float origTextWidth, origTextHeight;

            fb->GetTextSize(m_Info.chart.info.name, baseFontSize, &origTextWidth, &origTextHeight);
            fb->GetTextSize(m_Info.chart.info.level, scaledFontSize, &textWidth, &textHeight);

            float yOff = (origTextHeight - textHeight) * 0.5f;

            fb->DrawTextTTF(
                songNameX,
                baseY + yOff,
                m_Info.chart.info.name,
                Vec4(1.0f, DEBUG ? 0.75f : 1.0f),
                scaledFontSize
            );

            fb->DrawTextTTF(
                levelX,
                baseY + yOff,
                m_Info.chart.info.level,
                Vec4(1.0f, DEBUG ? 0.75f : 1.0f),
                scaledFontSize,
                1.0f
            );
        }
    }

    void Application::RenderSubInfo(float t, Framebuffer* fb) const {
        if (m_Info.chart.info.composer != "") {
            fb->DrawTextTTF(
                0.0f, m_Height * 1054.0f / 1080.0f,
                "Composer: " + m_Info.chart.info.composer,
                Vec4(1.0f, 0.5f), m_Width * 18.0f / 1920.0f
            );
        }

        if (m_Info.chart.info.charter != "") {
            fb->DrawTextTTF(
                m_Width, m_Height * 1054.0f / 1080.0f,
                "Charter: " + m_Info.chart.info.charter,
                Vec4(1.0f, 0.5f), m_Width * 18.0f / 1920.0f, 1.0f
            );
        }

        if (m_Info.chart.info.illustrator != "") {
            fb->DrawTextTTF(
                m_Width, m_Height * 13.0f / 1080.0f,
                "Illustrator: " + m_Info.chart.info.illustrator,
                Vec4(1.0f, 0.5f), m_Width * 18.0f / 1920.0f, 1.0f
            );
        }

        std::string timeStr;

        auto fmt = [](float v) -> std::string {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2) << v;
            return oss.str();
        };

        if (!DEBUG || m_Info.chart.data.judgeLines.size() == 0) {
            timeStr = fmt(t / m_Info.chart.data.time * 100.0) + "% " + fmt(t) + "s/" + fmt(m_Info.chart.data.time) + "s";
        } else {
            std::vector<size_t> BpmIndexes;
            for (size_t i = 0; i < m_Info.chart.data.judgeLines.size(); i++) {
                bool has = false;
                for (size_t j = 0; j < BpmIndexes.size(); j++) {
                    if (m_Info.chart.data.judgeLines[BpmIndexes[j]].bpm ==
                        m_Info.chart.data.judgeLines[i].bpm) {
                        has = true;
                        break;
                    }
                }
                if (!has) BpmIndexes.push_back(i);
            }
            std::string bpmStr;
            for (size_t i = 0; i < BpmIndexes.size(); i++) {
                auto& line = m_Info.chart.data.judgeLines[BpmIndexes[i]];
                int beat1 = (int)(line.sec2beat(t, m_Info.chart.data.offset));
                int beat2 = (int)(line.sec2beat(m_Info.chart.data.time, m_Info.chart.data.offset));

                if (BpmIndexes.size() == 1) {
                    bpmStr += std::to_string(beat1) + "/" + std::to_string(beat2);
                }
                else {
                    bpmStr += "[" + fmt(line.bpm) + "] " + std::to_string(beat1) + "/" + std::to_string(beat2);
                }

                if (i != BpmIndexes.size() - 1) bpmStr += " ";
            }
            float percent = t / m_Info.chart.data.time * 100.0f;
            timeStr = fmt(percent) + "% " + fmt(t) + "s/" + fmt(m_Info.chart.data.time) + "s (" + bpmStr + ")";
        }

        float w;
        fb->GetTextSize(timeStr, m_Width * 0.01f, &w, nullptr);
        if (w >= m_Width * 0.5f) {
            fb->DrawTextTTF(0, m_Height * 12.0f / 1080.0f, timeStr.c_str(),
                Vec4(1.0f, 1.0f, 1.0f, 0.75f), m_Width * 0.01f / (w / (m_Width * 0.5f))
            );
        } else {
            fb->DrawTextTTF(0, m_Height * 12.0f / 1080.0f, timeStr.c_str(),
                Vec4(1.0f, 1.0f, 1.0f, 0.75f), m_Width * 0.01f
            );
        }

        fb->DrawTextTTF(
            m_Width / 2, m_Height * 1054.0f / 1080.0f, m_UI.info,
            Vec4(1.0f, 0.5f), m_Width * 20.0f / 1920.0f, 0.5f
        );

        if (m_Info.size < 1.0f) {
            float x1 = (m_Width - m_Width * m_Info.size) / 2.0f;
            float y1 = (m_Height - m_Height * m_Info.size) / 2.0f;
            float x2 = m_Width - x1;
            float y2 = m_Height - y1;
            fb->DrawLine(x1, y1, x1, y2, 1.0f, Vec4(1.0f, 0.5f));
            fb->DrawLine(x1, y1, x2, y1, 1.0f, Vec4(1.0f, 0.5f));
            fb->DrawLine(x2, y2, x1, y2, 1.0f, Vec4(1.0f, 0.5f));
            fb->DrawLine(x2, y2, x2, y1, 1.0f, Vec4(1.0f, 0.5f));
        }
    }

    void Application::RenderDebugInfo(
        float t, int& combo, Framebuffer* fb,
        const std::vector<BlockArea>& blockAreas,
        const std::vector<float>& beats,
        const std::vector<EventsValue>& evs, const std::vector<EventsValue>& evso,
        const std::vector<float>& fps,
        const std::vector<float>& sins, const std::vector<float>& coss,
        float viewFp, float size
    ) {

        const float PGRW_TIMES_WIDTH = PGRW * m_Width * m_Info.size;
        std::vector<std::string> noteStrs;
        std::vector<float> alphas;
        int n = 0;
        for (int i = 0; i < m_Info.chart.data.clickCollection.size(); i++) {
            HitFx& nm = m_Info.chart.data.clickCollection[i];
            JudgeLine& line = m_Info.chart.data.judgeLines[nm.note.line];

            float p = (t - nm.note.secTime)
                / (30.0f / Min(m_Info.chart.data.judgeLines[nm.note.line].bpm, 15 * m_Info.FPS));

            if (p < 0.0f) continue;
            if (p > 1.0f) continue;

            EventsValue ev = line.getState(nm.time, m_Info.chart.data.offset, true);
            float alpha = 1.0f - p;
            ApplyScreenTransform(ev, m_Width, m_Height, size);

            float posX = ev.x;
            float posY = ev.y;
            float rotRad = ev.rotate * PI_OVER_180;
            float cosRot = cos(rotRad);
            float sinRot = sin(rotRad);
            float offsetX = nm.note.positionX * PGRW_TIMES_WIDTH;

            float finalX = posX + offsetX * cosRot;
            float finalY = posY - offsetX * sinRot;

            char PosXBuf[32];
            char speedBuf[32];

            const char* typeStr = "";

            switch (nm.note.type) {
            case 1:
                typeStr = "Tap";
                break;
            case 2:
                typeStr = "Drag";
                break;
            case 3:
                typeStr = "Hold";
                break;
            case 4:
                typeStr = "Flick";
                break;
            }

            float beatt = line.sec2beat(t, m_Info.chart.data.offset);
            float lineFp = line.getFp(beatt);
            float noteFp = (nm.note.floorPosition - lineFp) * PGRH * (PGRBEAT / line.bpm) * m_Height * size;

            EventsValue nev = line.getState(Max(t, nm.note.secTime), m_Info.chart.data.offset);

            sprintf(PosXBuf, "%.2f", nm.note.positionX);
            if (nm.note.isHold) {
                if (nev.speed != nm.note.speed) {
                    sprintf(speedBuf, "%.2f : ", nm.note.speed / nev.speed);
                }
                else speedBuf[0] = 0;
            } else if (nm.note.speed != 1.0f) {
                sprintf(speedBuf, "%.2f : ", nm.note.speed);
            }
            else speedBuf[0] = 0;


            std::string noteStr = "["
                + std::to_string(nm.note.line)
                + "]" + typeStr
                + " : " + speedBuf
                + PosXBuf
                + " : " + std::to_string((int)(nm.note.time + 0.5f));

            if (nm.note.isHold) {
                noteStr += " / " + std::to_string((int)(nm.note.time + nm.note.holdTime + 0.5f));
            }
            if (!nm.note.isAbove) noteStr += " (Below)";

            noteStrs.push_back(noteStr);
            alphas.push_back(alpha);

            fb->DrawTextTTF(
                finalX, finalY,
                std::to_string(n), Vec4(1.0f, 1.0f, 1.0f, alpha), m_Width * 0.01f, 0.5f, 0.5f
            );
            n++;
        }

        float Ny = 76.0f / 1080.0f * m_Height;
        float NSize = noteStrs.size() <= 20 ?
            m_Width * 0.01f :
            m_Width * 0.01f / (noteStrs.size() / 20.0f);
        float No = noteStrs.size() <= 20 ?
            20.0f / 1080.0f * m_Height :
            20.0f / 1080.0f * m_Height / (noteStrs.size() / 20.0f);

        for (int i = 0; i < noteStrs.size(); i++) {
            fb->DrawTextTTF(
                m_Width, Ny,
                noteStrs[i],
                Vec4(Vec3(1.0f), 0.5f * alphas[i]), NSize, 1.0f
            );

            Ny += No;
        }

        std::vector<std::string> LineStrs;
        char Lbuf[256];
        for (int i = (int)m_Info.chart.data.judgeLines.size() - 1; i >= 0; i--) {
            EventsValue ev = evs[i];
            float sx = ev.x / m_Width;
            float sy = ev.y / m_Height;

            if (sx < 0.1f || sx > 0.9f || sy < 0.1f || sy > 0.9f || ev.alpha < 0.0f) {
                sprintf(
                    Lbuf, "[%d](%.2f, %.2f) : %dd : %.2f : %.2f",
                    i, evso[i].x, evso[i].y, (int)ev.rotate, ev.alpha, ev.speed
                );
                LineStrs.push_back(Lbuf);
            }
        }

        float Ly = 1000.0f / 1080.0f * m_Height;
        float LSize = LineStrs.size() <= 20 ?
            m_Width * 0.01f :
            m_Width * 0.01f / (LineStrs.size() / 20.0f);
        float Lo = LineStrs.size() <= 20 ?
            20.0f / 1080.0f * m_Height :
            20.0f / 1080.0f * m_Height / (LineStrs.size() / 20.0f);

        for (int i = 0; i < LineStrs.size(); i++) {
            Ly -= Lo;

            fb->DrawTextTTF(
                0.0f, Ly,
                LineStrs[i],
                Vec4(Vec3(1.0f), 0.5f), LSize
            );
        }

        std::vector<std::string> InfoStrs;
        size_t En = 0, An = 0;
        size_t EMove = 0, AMove = 0;
        size_t ERotate = 0, ARotate = 0;
        size_t EDisappear = 0, ADisappear = 0;
        size_t ESpeed = 0, ASpeed = 0;
        size_t EBlock = 0, ABlock = 0;
        ABlock = m_Info.chart.data.blockAreas.size();
        for (int i = 0; i < m_Info.chart.data.blockAreas.size(); i++) {
            if (m_Info.chart.data.blockAreas[i].appearTime <= t) {
                EBlock++;
            }
        }
        for (int i = 0; i < m_Info.chart.data.judgeLines.size(); i++) {
            JudgeLine line = m_Info.chart.data.judgeLines[i];
            An += line.notes.size();
            AMove += line.moveEvents.size();
            ARotate += line.rotateEvents.size();
            ADisappear += line.disappearEvents.size();
            ASpeed += line.speedEvents.size();
            En = combo;
            EMove += (size_t)findEvent(line.sec2beat(t, m_Info.chart.data.offset), line.moveEvents) + 1u;
            ERotate += (size_t)findEvent(line.sec2beat(t, m_Info.chart.data.offset), line.rotateEvents) + 1u;
            EDisappear += (size_t)findEvent(line.sec2beat(t, m_Info.chart.data.offset), line.disappearEvents) + 1u;
            ESpeed += (size_t)findEvent(line.sec2beat(t, m_Info.chart.data.offset), line.speedEvents) + 1u;
        }
        std::string Str;
        if (m_Info.chart.data.sameBPM && m_Info.chart.data.judgeLines.size() > 0) {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2);
            oss << "Offset: " << m_Info.chart.data.offset
                << " BPM: " << m_Info.chart.data.judgeLines[0].bpm;
            Str = oss.str();
        } else {
            std::ostringstream oss;
            oss << std::fixed << std::setprecision(2) << "Offset: " << m_Info.chart.data.offset << " BPM: ";
            for (size_t i = 0; i < m_Info.chart.data.bpmCount.size(); i++) {
                const auto& bpmData = m_Info.chart.data.bpmCount[i];
                oss << std::fixed << std::setprecision(2) << bpmData.first << " [";
                const auto& arr = bpmData.second.first;
                if (!arr.empty()) {
                    size_t k = 0;
                    while (k < arr.size()) {
                        int start = arr[k];
                        size_t endIdx = k;
                        while (endIdx + 1 < arr.size() && arr[endIdx + 1] == arr[endIdx] + 1) ++endIdx;
                        if (endIdx - k >= 2) oss << start << "-" << arr[endIdx];
                        else {
                            for (size_t p = k; p <= endIdx; ++p) {
                                if (p > k) oss << " ";
                                oss << arr[p];
                            }
                        }
                        k = endIdx + 1;
                        if (k < arr.size()) oss << " ";
                    }
                }
                if (i == m_Info.chart.data.bpmCount.size() - 1) oss << "]";
                else oss << "] ";
            }
            Str = oss.str();
        }

        InfoStrs.push_back(Str);
        if (!m_Info.chart.data.blockAreas.empty()) InfoStrs.push_back("BlockArea : " + std::to_string(EBlock) + " / " + std::to_string(ABlock));
        InfoStrs.push_back("SpeedEvent : " + std::to_string(ESpeed) + " / " + std::to_string(ASpeed));
        InfoStrs.push_back("DisappearEvent : " + std::to_string(EDisappear) + " / " + std::to_string(ADisappear));
        InfoStrs.push_back("RotateEvent : " + std::to_string(ERotate) + " / " + std::to_string(ARotate));
        InfoStrs.push_back("MoveEvent : " + std::to_string(EMove) + " / " + std::to_string(AMove));
        InfoStrs.push_back("Note : " + std::to_string(En) + " / " + std::to_string(An));

        float Iy = 1000.0f / 1080.0f * m_Height;
        float ISize = InfoStrs.size() <= 20 ?
            m_Width * 0.01f :
            m_Width * 0.01f / (InfoStrs.size() / 20.0f);
        float Io = InfoStrs.size() <= 20 ?
            20.0f / 1080.0f * m_Height :
            20.0f / 1080.0f * m_Height / (InfoStrs.size() / 20.0f);

        for (int i = 0; i < InfoStrs.size(); i++) {
            Iy -= Io;

            fb->DrawTextTTF(
                m_Width, Iy,
                InfoStrs[i],
                Vec4(Vec3(1.0f), 0.5f), ISize, 1.0f
            );
        }

        std::vector<SpeedEventLine> vs;

        for (size_t i = 0; i < m_Info.chart.data.judgeLines.size(); i++) {
            JudgeLine line = m_Info.chart.data.judgeLines[i];
            for (const SpeedEvent& se : line.speedEvents) {
                float secTime = line.beat2sec(se.startTime, m_Info.chart.data.offset);
                if (
                    secTime + (30.0f / Min(m_Info.chart.data.judgeLines[i].bpm, 15 * m_Info.FPS)) 
                    > t && secTime <= t) {
                    vs.push_back(SpeedEventLine{ i, se.startTime, t - secTime, se.value });
                }
            }
        }

        std::sort(vs.begin(), vs.end(), [](const SpeedEventLine& a, const SpeedEventLine& b) {
            return a.stime < b.stime;
        });

        float Sy = 76.0f / 1080.0f * m_Height;
        float SSize = vs.size() <= 20 ? m_Width * 0.01f : m_Width * 0.01f / (vs.size() / 20.0f);
        float So = vs.size() <= 20 ?
            20.0f / 1080.0f * m_Height :
            20.0f / 1080.0f * m_Height / (vs.size() / 20.0f);

        char Sbuf[256];
        char speedBuf[256];
        char bpmBuf[256];

        for (const SpeedEventLine& v : vs) {
            float a = 1.0f - v.durtime /
                (30.0f / Min(m_Info.chart.data.judgeLines[v.line].bpm, 15 * m_Info.FPS));

            sprintf(speedBuf, "%.2f", (double)(v.v));
            sprintf(Sbuf, "[%zd]%d : %s", v.line, (int)(v.stime + 0.5f), speedBuf);

            fb->DrawTextTTF(
                0, Sy,
                Sbuf,
                Vec4(Vec3(1.0f), a * 0.5f),
                SSize
            );
            Sy += So;
        }
    }

    void Application::RenderCover(Framebuffer* fb) {
        float tmp = m_Info.size;
        m_Info.size = 1.0f;
        RenderBack(fb);
        m_Info.size = tmp;

        fb->DrawTexture(
            m_Width / 4.0f, m_Height * 138.0f / 1080.0f,
            m_Info.chart.image, m_Width / 2.0f
        );
        fb->DrawTextTTF(
            m_Width / 2.0f, m_Height * 828.0f / 1080.0f,
            m_UI.title, Vec4(PCOLOR, 1.0f), m_Height * 0.15f, 0.5f, 0.5f
        );
    }

    void Application::Render(float t, Framebuffer* fb, bool drawBack) {
        const float NOTE_SIZE_TIMES_SIZE = NOTE_SIZE * m_Info.size;
        const float noteW = NOTE_SIZE * m_Width * m_Info.size;
        const float size = m_Info.size;
        int combo = 0;
        const float viewFp = m_Height * 2.0f * (DEBUG ? 1 : size);
        std::vector<EventsValue> evs;
        std::vector<EventsValue> evso;
        std::vector<float> beats;
        std::vector<float> fps;
        std::vector<float> sins;
        std::vector<float> coss;
        std::vector<BlockArea> blockAreas;

        RenderPrepare(t, evs, evso, beats, fps, sins, coss, blockAreas, combo);
        if (drawBack) RenderBack(fb);
        if (m_UI.RenderJudgeLines) RenderJudgeLines(t, fb, beats, evs, fps, sins, coss);
        if (m_UI.RenderNotes) {
            RenderHoldNotes(t, fb, beats, evs, fps, sins, coss, viewFp);
            RenderTapNotes(t, fb, beats, evs, fps, sins, coss, viewFp);
        }
        if (m_UI.RenderEffects) RenderEffects(t, fb, blockAreas, noteW, size);
        if (m_UI.RenderUI) RenderUI(t, fb, combo, size);
        if (m_UI.RenderMainInfo) RenderMainInfo(t, fb);
        if (m_UI.RenderSubInfo) RenderSubInfo(t, fb);
        if (DEBUG && m_UI.RenderDebugInfo) {
            RenderDebugInfo(t, combo, fb, blockAreas, beats, evs, evso, fps, sins, coss, viewFp, size);
        }
    }

}
