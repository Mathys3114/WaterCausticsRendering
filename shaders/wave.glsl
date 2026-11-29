struct WaveSample {
    vec3 displacement;
    vec3 tangentX;
    vec3 tangentZ;
};

float random01(float seed)
{
    return fract(sin(seed * 127.1 + 311.7) * 43758.5453);
}

void addGerstnerWave(
    inout WaveSample wave,
    vec2 position,
    float time,
    float globalAmplitude,
    vec2 direction,
    float wavelength,
    float phaseSpeed,
    float amplitudeWeight,
    float choppiness,
    float seed
)
{
    direction = normalize(direction);
    float angleOffset = (random01(seed) - 0.5) * 0.18;
    float angleCosine = cos(angleOffset);
    float angleSine = sin(angleOffset);
    direction = vec2(
        angleCosine * direction.x - angleSine * direction.y,
        angleSine * direction.x + angleCosine * direction.y
    );
    wavelength *= mix(0.95, 1.05, random01(seed + 1.0));
    phaseSpeed *= mix(0.97, 1.03, random01(seed + 2.0));
    amplitudeWeight *= mix(0.92, 1.08, random01(seed + 3.0));

    float componentAmplitude = globalAmplitude * amplitudeWeight;
    float waveNumber = 6.2831853 / wavelength;
    float phaseOffset = 6.2831853 * random01(seed + 4.0);
    float phase = waveNumber * dot(direction, position)
        - waveNumber * phaseSpeed * time
        + phaseOffset;
    float sinePhase = sin(phase);
    float cosinePhase = cos(phase);
    float horizontalAmplitude = componentAmplitude * choppiness;

    wave.displacement += vec3(
        direction.x * horizontalAmplitude * cosinePhase,
        componentAmplitude * sinePhase,
        direction.y * horizontalAmplitude * cosinePhase
    );

    wave.tangentX += vec3(
        -horizontalAmplitude * waveNumber * direction.x * direction.x * sinePhase,
        componentAmplitude * waveNumber * direction.x * cosinePhase,
        -horizontalAmplitude * waveNumber * direction.x * direction.y * sinePhase
    );
    wave.tangentZ += vec3(
        -horizontalAmplitude * waveNumber * direction.x * direction.y * sinePhase,
        componentAmplitude * waveNumber * direction.y * cosinePhase,
        -horizontalAmplitude * waveNumber * direction.y * direction.y * sinePhase
    );
}

WaveSample evaluateWave(vec2 position, float time, float amplitude)
{
    WaveSample wave;
    wave.displacement = vec3(0.0);
    wave.tangentX = vec3(1.0, 0.0, 0.0);
    wave.tangentZ = vec3(0.0, 0.0, 1.0);

    addGerstnerWave(
        wave, position, time, amplitude, vec2(0.8, 0.6), 2.5, 0.80, 0.20, 0.65, 1.0
    );
    addGerstnerWave(
        wave, position, time, amplitude, vec2(-0.2, 1.0), 3.4, 0.66, 0.27, 0.70, 2.0
    );
    addGerstnerWave(
        wave, position, time, amplitude, vec2(0.3, 0.1), 2.5, 0.80, 0.10, 0.65, 3.0
    );
    addGerstnerWave(
        wave, position, time, amplitude, vec2(-0.2, 1.0), 3.4, 0.66, 0.27, 0.70, 4.0
    );
    addGerstnerWave(
        wave, position, time, amplitude, vec2(-0.8, 0.6), 3.5, 0.80, 0.10, 0.65, 5.0
    );
    addGerstnerWave(
        wave, position, time, amplitude, vec2(-0.2, 0.0), 3.4, 0.66, 0.27, 0.70, 6.0
    );

    return wave;
}
