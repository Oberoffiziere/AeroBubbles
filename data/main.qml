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
    property string phase: "hidden"
    property real lastFrameTime: 0
    property real elapsedSeconds: 0
    property var incomingPointerWave: null
    property var pointerWaves: []
    property var incomingCanvasGust: null
    property real canvasWindX: 0
    property real canvasWindY: 0
    property real canvasWindPower: 0
    property real canvasWindRemaining: 0
    property real canvasWindDuration: 0.30

    onIncomingPointerWaveChanged: root.addPointerWave(root.incomingPointerWave)
    onIncomingCanvasGustChanged: root.addCanvasGust(root.incomingCanvasGust)

    clip: true

    function randomBetween(minimum, maximum) {
        return minimum + Math.random() * (maximum - minimum)
    }

    function clamp(value, minimum, maximum) {
        return Math.max(minimum, Math.min(maximum, value))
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
        if (phase === "hidden")
            return

        var now = Date.now()
        var dt = clamp((now - lastFrameTime) / 1000, 0.001, 0.04)
        var motionDt = dt * clamp(root.bubbleSpeed, 0.25, 2.0)
        lastFrameTime = now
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
            source: index % 3 === 0 ? Qt.resolvedUrl("bubble-blue.png")
                  : index % 3 === 1 ? Qt.resolvedUrl("bubble-red.png")
                  : Qt.resolvedUrl("bubble-purple.png")
            fillMode: Image.PreserveAspectFit
            smooth: true
            mipmap: true
            cache: true
            opacity: 0.86
        }
    }

    Timer {
        interval: 16
        repeat: true
        running: root.phase !== "hidden"
        onTriggered: root.advanceSimulation()
    }

    onWidthChanged: root.adjustForOutputResize()
    onHeightChanged: root.adjustForOutputResize()
}
