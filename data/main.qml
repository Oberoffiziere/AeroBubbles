import QtQuick

Item {
    id: root

    // AeroBubbles is idle until the global KWin shortcut is pressed.
    // States: hidden -> entering -> active -> exiting -> hidden.
    property int bubbleCount: 16
    // Updated live by the native KWin effect configuration module.
    property real bubbleSpeed: 1.0
    property real pointerStrength: 1.0
    property real canvasWindStrength: 1.0
    property bool poppingEnabled: true
    property bool soundEnabled: true
    property bool fastCursorPopEnabled: true
    property bool blueBubblesEnabled: true
    property bool redBubblesEnabled: true
    property bool purpleBubblesEnabled: true
    property int particleCount: 260
    property real particleSizeScale: 1.0
    property real particleOpacity: 0.78
    property color particleBlueColor: "#83d8ff"
    property color particleRedColor: "#ff9db9"
    property color particlePurpleColor: "#c5a4ff"
    property string particleType: "fragment"
    property real fastPopSpeed: 1150
    property string phase: "hidden"
    property real lastFrameTime: 0
    property real elapsedSeconds: 0
    property var incomingPointerWave: null
    property var incomingBubblePop: null
    property var incomingFastCursorMove: null
    property var pointerWaves: []
    property var popParticles: []
    property bool particleAnimationActive: false
    property real particleCanvasLeft: 0
    property real particleCanvasTop: 0
    property real particleCanvasWidth: 1
    property real particleCanvasHeight: 1
    property var incomingCanvasGust: null
    property real canvasWindX: 0
    property real canvasWindY: 0
    property real canvasWindPower: 0
    property real canvasWindRemaining: 0
    property real canvasWindDuration: 0.30

    signal bubblePopped()

    onIncomingPointerWaveChanged: root.addPointerWave(root.incomingPointerWave)
    onIncomingBubblePopChanged: root.popBubbleAt(root.incomingBubblePop)
    onIncomingFastCursorMoveChanged: root.popBubbleAlongCursor(root.incomingFastCursorMove)
    onIncomingCanvasGustChanged: root.addCanvasGust(root.incomingCanvasGust)

    clip: true

    function randomBetween(minimum, maximum) {
        return minimum + Math.random() * (maximum - minimum)
    }

    function clamp(value, minimum, maximum) {
        return Math.max(minimum, Math.min(maximum, value))
    }

    function bubbleTypeFor(index) {
        var enabledTypes = []
        if (blueBubblesEnabled)
            enabledTypes.push(0)
        if (redBubblesEnabled)
            enabledTypes.push(1)
        if (purpleBubblesEnabled)
            enabledTypes.push(2)
        if (enabledTypes.length === 0)
            return 0
        return enabledTypes[index % enabledTypes.length]
    }

    function addPointerWave(data) {
        if (!data || phase === "hidden" || phase === "exiting")
            return

        var wave = {
            id: Number(data.sequence),
            x: Number(data.x),
            y: Number(data.y),
            dirX: Number(data.dirX),
            dirY: Number(data.dirY),
            power: Number(data.power),
            radius: 0,
            previousRadius: 0,
            radiusSpeed: 620,
            maximumRadius: 330,
            ringWidth: 24,
            hitBubbles: ({})
        }

        var nextWaves = pointerWaves.slice(0)
        nextWaves.push(wave)
        while (nextWaves.length > 7)
            nextWaves.shift()
        pointerWaves = nextWaves
    }

    function addCanvasGust(data) {
        if (!data || phase === "hidden" || phase === "exiting")
            return

        var dirX = Number(data.dirX)
        var dirY = Number(data.dirY)
        var length = Math.sqrt(dirX * dirX + dirY * dirY)
        if (length < 0.001)
            return

        canvasWindX = dirX / length
        canvasWindY = dirY / length
        canvasWindPower = clamp(Number(data.power), 0, 0.55)
        canvasWindRemaining = canvasWindDuration
    }

    function updateParticleCanvasBounds() {
        if (popParticles.length === 0)
            return

        // The drawing surface is sized once per burst, around the original
        // bubble bounds. It is not resized on every animation frame.
        var minX = width
        var minY = height
        var maxX = 0
        var maxY = 0
        for (var i = 0; i < popParticles.length; ++i) {
            var particle = popParticles[i]
            var extent = particle.boundRadius + Math.max(particle.length, particle.width) + 8
            minX = Math.min(minX, particle.centerX - extent)
            minY = Math.min(minY, particle.centerY - extent)
            maxX = Math.max(maxX, particle.centerX + extent)
            maxY = Math.max(maxY, particle.centerY + extent)
        }

        var left = clamp(minX, 0, Math.max(0, width - 1))
        var top = clamp(minY, 0, Math.max(0, height - 1))
        var right = clamp(maxX, left + 1, Math.max(left + 1, width))
        var bottom = clamp(maxY, top + 1, Math.max(top + 1, height))
        particleCanvasLeft = left
        particleCanvasTop = top
        particleCanvasWidth = Math.max(1, right - left)
        particleCanvasHeight = Math.max(1, bottom - top)
    }

    function addPopParticles(bubble, hitX, hitY) {
        if (!bubble)
            return

        // The film disintegrates across the whole visible disk. Fragments are
        // pulled back into the bubble's interior instead of being blasted out.
        var particleColor = bubble.bubbleType === 0 ? root.particleBlueColor
                : bubble.bubbleType === 1 ? root.particleRedColor : root.particlePurpleColor
        var centerX = bubble.x + bubble.size * 0.5
        var centerY = bubble.y + bubble.size * 0.5
        var radius = bubble.size * 0.445
        var sizeScale = clamp(root.particleSizeScale, 0.5, 2.5)
        var count = clamp(Math.round(root.particleCount), 4, 600)
        var nextParticles = popParticles.slice(0)

        // Bound simultaneous bursts so repeated taps cannot create an
        // unbounded Canvas workload. Keep the newest burst visually intact.
        var maximumLiveParticles = 900
        if (nextParticles.length + count > maximumLiveParticles)
            nextParticles = nextParticles.slice(Math.max(0, nextParticles.length + count - maximumLiveParticles))

        for (var i = 0; i < count; ++i) {
            // Uniform-by-area sampling keeps the fragments inside the complete
            // bubble silhouette, including its centre and the outer film.
            var sampleAngle = randomBetween(0, Math.PI * 2)
            var sampleRadius = Math.sqrt(Math.random()) * radius * 0.94
            var startX = centerX + Math.cos(sampleAngle) * sampleRadius
            var startY = centerY + Math.sin(sampleAngle) * sampleRadius

            var hitDistance = Math.sqrt((startX - hitX) * (startX - hitX)
                                        + (startY - hitY) * (startY - hitY))
            // The rupture front ripples through the inside, but the fragments
            // themselves collapse inward and stay within the original circle.
            var ruptureDelay = 0.008 + (hitDistance / Math.max(1, radius * 2)) * 0.055
                    + randomBetween(0, 0.012)

            var inwardX = centerX - startX
            var inwardY = centerY - startY
            var inwardLength = Math.sqrt(inwardX * inwardX + inwardY * inwardY)
            if (inwardLength < 0.001) {
                var fallbackAngle = randomBetween(0, Math.PI * 2)
                inwardX = Math.cos(fallbackAngle)
                inwardY = Math.sin(fallbackAngle)
            } else {
                inwardX /= inwardLength
                inwardY /= inwardLength
            }

            var directionAngle = Math.atan2(inwardY, inwardX) + randomBetween(-0.34, 0.34)
            var dirX = Math.cos(directionAngle)
            var dirY = Math.sin(directionAngle)
            var tangentX = -dirY
            var tangentY = dirX
            var tangentKick = randomBetween(-12, 12)

            var kind = root.particleType
            if (kind === "mixed") {
                var roll = Math.random()
                kind = roll < 0.78 ? "fragment"
                     : roll < 0.88 ? "droplet"
                     : roll < 0.97 ? "film" : "thread"
            }

            var length = 0
            var partWidth = 0
            if (kind === "fragment") {
                length = randomBetween(1.0, 2.6) * sizeScale
                partWidth = randomBetween(0.65, 1.5) * sizeScale
            } else if (kind === "droplet") {
                length = randomBetween(1.2, 2.2) * sizeScale
                partWidth = randomBetween(0.65, 1.15) * sizeScale
            } else if (kind === "thread") {
                length = randomBetween(2.2, 4.0) * sizeScale
                partWidth = randomBetween(0.25, 0.48) * sizeScale
            } else {
                length = randomBetween(1.8, 3.8) * sizeScale
                partWidth = randomBetween(0.35, 0.75) * sizeScale
            }

            var inwardSpeed = randomBetween(24, 58)
            var life = randomBetween(0.34, 0.58)
            nextParticles.push({
                kind: kind,
                x: startX,
                y: startY,
                centerX: centerX,
                centerY: centerY,
                boundRadius: radius,
                vx: dirX * inwardSpeed + tangentX * tangentKick,
                vy: dirY * inwardSpeed + tangentY * tangentKick,
                delay: ruptureDelay,
                life: life,
                maxLife: life,
                rotation: randomBetween(-Math.PI, Math.PI),
                angularVelocity: randomBetween(-5.0, 5.0),
                length: length,
                width: partWidth,
                curve: randomBetween(-0.45, 0.45),
                pull: randomBetween(0.55, 1.05),
                swirl: randomBetween(-0.12, 0.12),
                airDrag: randomBetween(2.0, 3.2),
                opacity: clamp(root.particleOpacity, 0.0, 1.0) * randomBetween(0.78, 1.0),
                phase: randomBetween(0, Math.PI * 2),
                flutter: randomBetween(3.0, 7.0),
                color: particleColor
            })
        }

        popParticles = nextParticles
        particleAnimationActive = popParticles.length > 0
        updateParticleCanvasBounds()
        popParticleCanvas.visible = popParticles.length > 0
        popParticleCanvas.requestPaint()
    }

    function popBubbleObject(bubble, hitX, hitY) {
        if (!bubble || !poppingEnabled || !bubble.spawned || !bubble.visible)
            return false

        addPopParticles(bubble, hitX, hitY)
        recycleBubble(bubble, Date.now())
        if (soundEnabled)
            bubblePopped()
        return true
    }

    function popBubbleAt(data) {
        if (!data || !poppingEnabled || phase === "hidden" || phase === "exiting")
            return

        var hitX = Number(data.x)
        var hitY = Number(data.y)

        // Repeater delegates are painted in ascending index order, so search
        // backwards and pop the topmost bubble when two overlap.
        for (var i = bubbleCount - 1; i >= 0; --i) {
            var bubble = bubbleRepeater.itemAt(i)
            if (!bubble || !bubble.spawned || !bubble.visible)
                continue

            var centerX = bubble.x + bubble.size * 0.5
            var centerY = bubble.y + bubble.size * 0.5
            var radius = bubble.size * 0.5
            var dx = hitX - centerX
            var dy = hitY - centerY
            if (dx * dx + dy * dy > radius * radius * 1.02 * 1.02)
                continue

            popBubbleObject(bubble, hitX, hitY)
            return
        }
    }

    function popBubbleAlongCursor(data) {
        if (!data || !poppingEnabled || !fastCursorPopEnabled
                || phase === "hidden" || phase === "exiting"
                || Number(data.speed) < fastPopSpeed)
            return

        var x0 = Number(data.fromX)
        var y0 = Number(data.fromY)
        var x1 = Number(data.x)
        var y1 = Number(data.y)
        var dx = x1 - x0
        var dy = y1 - y0
        var segmentLengthSquared = dx * dx + dy * dy
        if (segmentLengthSquared < 1)
            return

        var bestBubble = null
        var bestT = 2
        // The segment-circle test catches bubbles even when the cursor moves
        // farther than a bubble's diameter between two input samples.
        for (var i = 0; i < bubbleCount; ++i) {
            var bubble = bubbleRepeater.itemAt(i)
            if (!bubble || !bubble.spawned || !bubble.visible)
                continue

            var centerX = bubble.x + bubble.size * 0.5
            var centerY = bubble.y + bubble.size * 0.5
            var radius = bubble.size * 0.46
            var fx = x0 - centerX
            var fy = y0 - centerY
            var c = fx * fx + fy * fy - radius * radius
            var t = 2

            if (c <= 0) {
                t = 0
            } else {
                var b = 2 * (fx * dx + fy * dy)
                var discriminant = b * b - 4 * segmentLengthSquared * c
                if (discriminant < 0)
                    continue
                var rootDiscriminant = Math.sqrt(discriminant)
                var firstIntersection = (-b - rootDiscriminant) / (2 * segmentLengthSquared)
                var secondIntersection = (-b + rootDiscriminant) / (2 * segmentLengthSquared)
                if (firstIntersection >= 0 && firstIntersection <= 1)
                    t = firstIntersection
                else if (secondIntersection >= 0 && secondIntersection <= 1)
                    t = secondIntersection
            }

            // Choose the first bubble crossed along the cursor path.
            if (t >= 0 && t <= 1
                    && (t < bestT - 0.0001
                        || (Math.abs(t - bestT) <= 0.0001
                            && (!bestBubble || i > bestBubble.index)))) {
                bestT = t
                bestBubble = bubble
            }
        }

        if (bestBubble) {
            var hitX = x0 + dx * bestT
            var hitY = y0 + dy * bestT
            popBubbleObject(bestBubble, hitX, hitY)
        }
    }

    function advancePopParticles(dt) {
        if (popParticles.length === 0) {
            popParticleCanvas.visible = false
            particleAnimationActive = false
            return
        }

        // Compact the array in place to avoid allocating a new JS array every
        // frame. This keeps small bursts cheap even while bubbles keep moving.
        var writeIndex = 0
        for (var readIndex = 0; readIndex < popParticles.length; ++readIndex) {
            var particle = popParticles[readIndex]
            if (particle.delay > 0) {
                particle.delay = Math.max(0, particle.delay - dt)
                popParticles[writeIndex++] = particle
                continue
            }

            particle.life -= dt
            if (particle.life <= 0)
                continue

            // A gentle centre pull and a small tangential swirl make each
            // flake collapse inside the bubble instead of flying outward.
            var toCenterX = particle.centerX - particle.x
            var toCenterY = particle.centerY - particle.y
            particle.vx += (toCenterX * particle.pull - toCenterY * particle.swirl) * dt
            particle.vy += (toCenterY * particle.pull + toCenterX * particle.swirl) * dt
            var drag = Math.exp(-particle.airDrag * dt)
            particle.vx *= drag
            particle.vy *= drag
            particle.x += particle.vx * dt
            particle.y += particle.vy * dt
            particle.rotation += particle.angularVelocity * dt
            particle.angularVelocity *= Math.exp(-2.0 * dt)
            particle.phase += particle.flutter * dt

            // Numerical safety: a particle never escapes the original
            // bubble silhouette, even when a touch/click arrives at its rim.
            var offsetX = particle.x - particle.centerX
            var offsetY = particle.y - particle.centerY
            var distanceSquared = offsetX * offsetX + offsetY * offsetY
            var radiusSquared = particle.boundRadius * particle.boundRadius
            if (distanceSquared > radiusSquared) {
                var distance = Math.sqrt(distanceSquared)
                var nx = offsetX / distance
                var ny = offsetY / distance
                particle.x = particle.centerX + nx * particle.boundRadius
                particle.y = particle.centerY + ny * particle.boundRadius
                var outwardVelocity = particle.vx * nx + particle.vy * ny
                if (outwardVelocity > 0) {
                    particle.vx -= nx * outwardVelocity * 1.6
                    particle.vy -= ny * outwardVelocity * 1.6
                }
            }
            popParticles[writeIndex++] = particle
        }

        popParticles.length = writeIndex
        if (writeIndex === 0) {
            popParticleCanvas.visible = false
            particleAnimationActive = false
            return
        }

        particleAnimationActive = true
        popParticleCanvas.visible = true
        popParticleCanvas.requestPaint()
    }

    function advancePointerWaves(dt) {
        if (pointerWaves.length === 0)
            return

        var remaining = []
        for (var i = 0; i < pointerWaves.length; ++i) {
            var wave = pointerWaves[i]
            wave.previousRadius = wave.radius
            wave.radius += wave.radiusSpeed * dt
            if (wave.radius <= wave.maximumRadius + wave.ringWidth + 4)
                remaining.push(wave)
        }
        pointerWaves = remaining
    }

    function applyPointerWaves(bubble, bubbleIndex) {
        if (pointerWaves.length === 0)
            return

        var centerX = bubble.x + bubble.size * 0.5
        var centerY = bubble.y + bubble.size * 0.5

        for (var i = 0; i < pointerWaves.length; ++i) {
            var wave = pointerWaves[i]
            if (wave.hitBubbles[bubbleIndex])
                continue

            var dx = centerX - wave.x
            var dy = centerY - wave.y
            var distance = Math.sqrt(dx * dx + dy * dy)
            var halfBand = wave.ringWidth + bubble.size * 0.10

            // The expanding ring hits a bubble once as its front passes it.
            var frontReachedBubble = wave.previousRadius <= distance + halfBand
                                    && wave.radius >= distance - halfBand
            if (!frontReachedBubble || distance > wave.maximumRadius + halfBand)
                continue

            wave.hitBubbles[bubbleIndex] = true

            var nx = distance > 0.5 ? dx / distance : -wave.dirX
            var ny = distance > 0.5 ? dy / distance : -wave.dirY
            var sizeFactor = Math.pow(70 / clamp(bubble.size, 38, 140), 0.28)
            var effectivePower = wave.power * clamp(root.pointerStrength, 0, 2)
            var radialImpulse = 185 * effectivePower * sizeFactor
            var swipeImpulse = 48 * effectivePower

            bubble.waveVx += nx * radialImpulse + wave.dirX * swipeImpulse
            bubble.waveVy += ny * radialImpulse + wave.dirY * swipeImpulse
            bubble.waveVx = clamp(bubble.waveVx, -300, 300)
            bubble.waveVy = clamp(bubble.waveVy, -280, 280)
        }
    }

    function makeBubbleReady(bubble, lane, now, delay) {
        var cellWidth = width / bubbleCount
        var minimumSize = Math.max(42, Math.min(68, cellWidth * 0.58))
        var maximumSize = Math.max(minimumSize + 8, Math.min(132, cellWidth * 0.95))

        bubble.size = randomBetween(minimumSize, maximumSize)
        var centerX = (lane + 0.5) * cellWidth
        var horizontalJitter = randomBetween(-cellWidth * 0.20, cellWidth * 0.20)
        bubble.x = clamp(centerX - bubble.size * 0.5 + horizontalJitter,
                         0, Math.max(0, width - bubble.size))

        // The top edge of each bubble begins just inside the bottom edge.
        // Its lower part is still outside the output, so it visibly rises
        // from beneath the screen rather than popping into view.
        bubble.y = height - bubble.size * randomBetween(0.06, 0.28)
        bubble.vx = randomBetween(-13, 13)
        bubble.vy = -randomBetween(48, 82)
        bubble.waveVx = 0
        bubble.waveVy = 0
        bubble.mass = bubble.size * bubble.size
        bubble.windPhase = randomBetween(0, Math.PI * 2)
        bubble.windFrequency = randomBetween(0.20, 0.36)
        bubble.windStrength = randomBetween(2.5, 5.5)
        bubble.spawnAt = now + delay
        bubble.spawned = false
        bubble.exitSpeed = -135
        bubble.visible = false
    }

    function startBubbles() {
        if (width <= 1 || height <= 1 || bubbleRepeater.count !== bubbleCount)
            return

        phase = "entering"
        elapsedSeconds = 0
        lastFrameTime = Date.now()

        // Shuffle horizontal lanes, then stagger spawn times. This spreads
        // the first wave across the whole bottom edge without a corner pile.
        var lanes = []
        for (var lane = 0; lane < bubbleCount; ++lane)
            lanes.push(lane)

        for (var shuffle = lanes.length - 1; shuffle > 0; --shuffle) {
            var swap = Math.floor(Math.random() * (shuffle + 1))
            var temporary = lanes[shuffle]
            lanes[shuffle] = lanes[swap]
            lanes[swap] = temporary
        }

        var now = Date.now()
        for (var i = 0; i < bubbleCount; ++i) {
            var bubble = bubbleRepeater.itemAt(i)
            if (!bubble)
                continue
            makeBubbleReady(bubble, lanes[i], now, randomBetween(0, 2800))
        }
    }

    function sendBubblesAway() {
        if (phase === "hidden")
            return

        phase = "exiting"
        pointerWaves = []
        canvasWindRemaining = 0
        canvasWindPower = 0
        for (var i = 0; i < bubbleCount; ++i) {
            var bubble = bubbleRepeater.itemAt(i)
            if (!bubble || !bubble.spawned)
                continue

            // Fade out is not used: each existing bubble gets a smooth
            // upward acceleration and naturally leaves through the top edge.
            bubble.exitSpeed = -randomBetween(125, 170)
            bubble.windStrength = 0
            bubble.waveVx = 0
            bubble.waveVy = 0
        }
    }

    function toggleBubbles() {
        if (phase === "hidden" || phase === "exiting")
            startBubbles()
        else
            sendBubblesAway()
    }

    function keepBubbleInsideHorizontally(bubble) {
        var maximumX = Math.max(0, width - bubble.size)

        if (bubble.x < 0) {
            bubble.x = 0
            if (bubble.vx < 0)
                bubble.vx = -bubble.vx * 0.82
        } else if (bubble.x > maximumX) {
            bubble.x = maximumX
            if (bubble.vx > 0)
                bubble.vx = -bubble.vx * 0.82
        }
    }

    function recycleBubble(bubble, now) {
        // Recycle only while the effect is active. The new bubble waits below
        // the edge and joins the stream after a random pause.
        var lane = Math.floor(Math.random() * bubbleCount)
        var cellWidth = width / bubbleCount
        var centerX = (lane + 0.5) * cellWidth
        bubble.x = clamp(centerX - bubble.size * 0.5
                         + randomBetween(-cellWidth * 0.28, cellWidth * 0.28),
                         0, Math.max(0, width - bubble.size))
        bubble.y = height - bubble.size * randomBetween(0.04, 0.22)
        bubble.vx = randomBetween(-14, 14)
        bubble.vy = -randomBetween(48, 82)
        bubble.waveVx = 0
        bubble.waveVy = 0
        bubble.windPhase = randomBetween(0, Math.PI * 2)
        bubble.windFrequency = randomBetween(0.20, 0.36)
        bubble.windStrength = randomBetween(2.5, 5.5)
        bubble.spawnAt = now + randomBetween(450, 2300)
        bubble.spawned = false
        bubble.visible = false
    }

    function resolveCollisions() {
        // Gentle collision response prevents obvious intersections without
        // making the bubbles look like hard pinballs.
        for (var pass = 0; pass < 2; ++pass) {
            for (var i = 0; i < bubbleCount; ++i) {
                var first = bubbleRepeater.itemAt(i)
                if (!first || !first.spawned)
                    continue

                for (var j = i + 1; j < bubbleCount; ++j) {
                    var second = bubbleRepeater.itemAt(j)
                    if (!second || !second.spawned)
                        continue

                    var dx = (second.x + second.size * 0.5) - (first.x + first.size * 0.5)
                    var dy = (second.y + second.size * 0.5) - (first.y + first.size * 0.5)
                    var minimumDistance = (first.size + second.size) * 0.5
                    var distanceSquared = dx * dx + dy * dy

                    if (distanceSquared >= minimumDistance * minimumDistance)
                        continue

                    var distance = Math.sqrt(Math.max(distanceSquared, 0.0001))
                    var nx = dx / distance
                    var ny = dy / distance
                    var inverseMassFirst = 1 / first.mass
                    var inverseMassSecond = 1 / second.mass
                    var inverseMassSum = inverseMassFirst + inverseMassSecond
                    var overlap = minimumDistance - distance
                    var correction = Math.max(0, overlap - 0.15) * 0.68 / inverseMassSum

                    first.x -= nx * correction * inverseMassFirst
                    first.y -= ny * correction * inverseMassFirst
                    second.x += nx * correction * inverseMassSecond
                    second.y += ny * correction * inverseMassSecond

                    var relativeVelocityX = second.vx - first.vx
                    var relativeVelocityY = second.vy - first.vy
                    var velocityAlongNormal = relativeVelocityX * nx + relativeVelocityY * ny

                    if (velocityAlongNormal < 0) {
                        var restitution = 0.52
                        var impulse = -(1 + restitution) * velocityAlongNormal / inverseMassSum
                        first.vx -= impulse * inverseMassFirst * nx
                        first.vy -= impulse * inverseMassFirst * ny
                        second.vx += impulse * inverseMassSecond * nx
                        second.vy += impulse * inverseMassSecond * ny
                    }
                }
            }
        }

        for (var k = 0; k < bubbleCount; ++k) {
            var bubble = bubbleRepeater.itemAt(k)
            if (bubble && bubble.spawned)
                keepBubbleInsideHorizontally(bubble)
        }
    }

    function advanceSimulation() {
        if (phase === "hidden" && popParticles.length === 0)
            return

        var now = Date.now()
        var dt = clamp((now - lastFrameTime) / 1000, 0.001, 0.04)
        lastFrameTime = now
        advancePopParticles(dt)

        if (phase === "hidden")
            return

        var motionDt = dt * clamp(root.bubbleSpeed, 0.25, 2.0)
        elapsedSeconds += motionDt
        advancePointerWaves(motionDt)
        canvasWindRemaining = Math.max(0, canvasWindRemaining - motionDt)
        var canvasWindFade = canvasWindRemaining > 0
                ? Math.pow(canvasWindRemaining / canvasWindDuration, 1.35) : 0

        var allInitialBubblesSpawned = true
        var visibleCount = 0

        for (var i = 0; i < bubbleCount; ++i) {
            var bubble = bubbleRepeater.itemAt(i)
            if (!bubble)
                continue

            if (!bubble.spawned) {
                if (phase !== "exiting" && now >= bubble.spawnAt) {
                    bubble.spawned = true
                    bubble.visible = true
                } else if (phase === "entering") {
                    allInitialBubblesSpawned = false
                }
            }

            if (!bubble.spawned)
                continue

            visibleCount++

            if (phase === "exiting") {
                // Ease into a faster, mostly vertical ascent instead of
                // instantly changing the direction or speed.
                bubble.vy += (bubble.exitSpeed - bubble.vy) * Math.min(1, motionDt * 1.65)
                bubble.vx *= Math.pow(0.08, motionDt)
            } else {
                var wind = elapsedSeconds * bubble.windFrequency + bubble.windPhase
                bubble.vx += Math.sin(wind) * bubble.windStrength * motionDt
                bubble.vy += Math.cos(wind * 0.77 + bubble.windPhase)
                              * bubble.windStrength * 0.10 * motionDt
                // The bubbles keep buoyancy and never start falling down.
                bubble.vy = clamp(bubble.vy, -112, -38)
                applyPointerWaves(bubble, i)

                // A short, soft counter-gust when the Konveyor canvas or a
                // virtual desktop moves. The extra velocity uses the same
                // damping as pointer waves, so the bubbles gently settle back.
                if (canvasWindFade > 0) {
                    var sizeFactor = Math.pow(70 / clamp(bubble.size, 38, 140), 0.25)
                    var acceleration = 240 * canvasWindPower
                            * clamp(root.canvasWindStrength, 0, 7)
                            * canvasWindFade * sizeFactor
                    bubble.waveVx += canvasWindX * acceleration * motionDt
                    bubble.waveVy += canvasWindY * acceleration * motionDt
                }
            }

            bubble.x += (bubble.vx + bubble.waveVx) * motionDt
            bubble.y += (bubble.vy + bubble.waveVy) * motionDt
            var waveDamping = Math.pow(0.12, motionDt)
            bubble.waveVx *= waveDamping
            bubble.waveVy *= waveDamping
            keepBubbleInsideHorizontally(bubble)

            if (phase === "active" && bubble.y + bubble.size < -bubble.size * 0.15) {
                recycleBubble(bubble, now)
                visibleCount--
            } else if (phase === "exiting" && bubble.y + bubble.size < 0) {
                bubble.spawned = false
                bubble.visible = false
                visibleCount--
            }
        }

        if (phase === "entering" && allInitialBubblesSpawned)
            phase = "active"

        if (phase === "active")
            resolveCollisions()

        if (phase === "exiting" && visibleCount <= 0)
            phase = "hidden"
    }

    function adjustForOutputResize() {
        if (phase === "hidden")
            return

        for (var i = 0; i < bubbleCount; ++i) {
            var bubble = bubbleRepeater.itemAt(i)
            if (bubble && bubble.spawned)
                keepBubbleInsideHorizontally(bubble)
        }
    }

    Repeater {
        id: bubbleRepeater
        model: root.bubbleCount

        delegate: Image {
            id: bubble
            required property int index

            property real size: 0
            property int bubbleType: root.bubbleTypeFor(index)
            property real vx: 0
            property real vy: 0
            property real waveVx: 0
            property real waveVy: 0
            property real mass: 1
            property real windPhase: 0
            property real windFrequency: 0.28
            property real windStrength: 4
            property real spawnAt: 0
            property real exitSpeed: -135
            property bool spawned: false

            width: size
            height: size
            visible: false
            source: bubbleType === 0 ? Qt.resolvedUrl("bubble-blue.png")
                  : bubbleType === 1 ? Qt.resolvedUrl("bubble-red.png")
                  : Qt.resolvedUrl("bubble-purple.png")
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true
            cache: true
            opacity: 0.86
        }
    }

    Canvas {
        id: popParticleCanvas
        x: root.particleCanvasLeft
        y: root.particleCanvasTop
        width: root.particleCanvasWidth
        height: root.particleCanvasHeight
        z: 10
        visible: false
        antialiasing: false

        onPaint: {
            var particles = root.popParticles
            var context = getContext("2d")
            context.clearRect(0, 0, width, height)
            context.lineCap = "round"
            context.lineJoin = "round"

            for (var i = 0; i < particles.length; ++i) {
                var particle = particles[i]
                var lifeRatio = Math.max(0, particle.life / particle.maxLife)
                var fade = Math.min(1, lifeRatio / 0.28)
                var collapse = 0.18 + 0.82 * lifeRatio
                var flutter = 0.86 + 0.14 * Math.sin(particle.phase)
                var x = particle.x - root.particleCanvasLeft
                var y = particle.y - root.particleCanvasTop
                var angle = particle.rotation
                var ux = Math.cos(angle)
                var uy = Math.sin(angle)
                var nx = -uy
                var ny = ux
                var halfLength = particle.length * 0.5 * collapse
                var halfWidth = particle.width * 0.5 * flutter * collapse

                context.globalAlpha = particle.opacity * fade
                context.fillStyle = particle.color
                context.strokeStyle = particle.color
                context.lineWidth = Math.max(0.35, particle.width * 0.38)
                context.beginPath()

                if (particle.kind === "thread") {
                    context.moveTo(x - ux * halfLength, y - uy * halfLength)
                    context.lineTo(x - nx * halfWidth * 0.7, y - ny * halfWidth * 0.7)
                    context.lineTo(x + ux * halfLength, y + uy * halfLength)
                    context.stroke()
                } else if (particle.kind === "droplet") {
                    context.moveTo(x - ux * halfLength, y - uy * halfLength)
                    context.quadraticCurveTo(x + ux * halfLength * 0.15 - nx * halfWidth,
                                             y + uy * halfLength * 0.15 - ny * halfWidth,
                                             x + ux * halfLength, y + uy * halfLength)
                    context.quadraticCurveTo(x + ux * halfLength * 0.12 + nx * halfWidth,
                                             y + uy * halfLength * 0.12 + ny * halfWidth,
                                             x - ux * halfLength, y - uy * halfLength)
                    context.closePath()
                    context.fill()
                } else {
                    // A tiny irregular soap-film fleck, drawn directly in
                    // canvas coordinates without per-particle transforms.
                    context.moveTo(x - ux * halfLength, y - uy * halfLength)
                    context.lineTo(x + ux * halfLength * 0.45 - nx * halfWidth,
                                   y + uy * halfLength * 0.45 - ny * halfWidth)
                    context.lineTo(x + ux * halfLength, y + uy * halfLength)
                    context.lineTo(x - ux * halfLength * 0.08 + nx * halfWidth * 0.78,
                                   y - uy * halfLength * 0.08 + ny * halfWidth * 0.78)
                    context.closePath()
                    if (particle.kind === "film") {
                        context.globalAlpha *= 0.78
                        context.stroke()
                    } else {
                        context.fill()
                    }
                }
            }
            context.globalAlpha = 1
        }
    }

    Timer {
        interval: 20
        repeat: true
        running: root.phase !== "hidden" || root.particleAnimationActive
        onTriggered: root.advanceSimulation()
    }

    onWidthChanged: root.adjustForOutputResize()
    onHeightChanged: root.adjustForOutputResize()
}
