#include <GL/glut.h>
#include <GL/glu.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define WIN_W 1280
#define WIN_H 720
#define FPS 60.0f
#define DURATION_SEC 360.0f
#define TOTAL_FRAMES ((int)(FPS * DURATION_SEC))
#define PI 3.141592653589f

#define TERRAIN_SIZE 80
#define MAX_SEEDS 10
#define MAX_PARTICLES 1500

typedef struct { float r, g, b, a; } Color;
typedef struct { float x, y, z; } Vec3;
typedef struct { Vec3 pos, vel; float life; int type; } Particle;

typedef struct {
    Vec3 pos;
    int alive;
    float growth;
    int deathPhase; 
    int deathCause; 
    float deathTime;
} Plant;

typedef struct { const char *title, *l1, *l2, *l3, *l4; } Beat;

// --- STATE VARIABLES ---
static float currentFrame = 0; // Float to handle slow-motion
static int paused = 0;
static float playSpeed = 1.0f; // Multiplier: 0.25x to 16x

static float terrain[TERRAIN_SIZE][TERRAIN_SIZE];
static Particle particles[MAX_PARTICLES];
static Plant plants[MAX_SEEDS];
static GLUquadric* quadric;
static float lightning = 0.0f;

static Beat beats[8] = {
    {"Early Spring", "The farmer sows exactly ten seeds across the wide, empty hills.", "Each seed is a tiny anchor of life in a vast, silent world.", "They must grow slowly, gathering strength from the deep soil.", "Only the patient and resilient will survive what is to come."},
    {"The Monsoon Flood", "Spring rains turn into a relentless, surging flood.", "Water pools in the low valleys, drowning the youngest sprouts.", "A few weak seeds are swept away before their roots can hold.", "The terrain is harsh, and the lowlands are no place for the weak."},
    {"Summer Selection", "The survivors compete for the limited resources of the hillside.", "Growth is a slow battle for sunlight and territory.", "If two trees grow too close, the weaker is choked out by shadow.", "The landscape is thinning, leaving only the most isolated to thrive."},
    {"The Great Drought", "The sun turns the grass into a sun-baked, brittle gold.", "The earth cracks under the pressure of the intense heatwave.", "Trees with shallow roots wither and rot in the baking heat.", "Water is now the most precious treasure in the world."},
    {"Autumn Hurricane", "A dark, violent storm descends with hurricane-force winds.", "The sky is lit by erratic lightning as the gale shrieks.", "Stiff, unyielding trees snap under the pressure of the wind.", "Flexible survivors learn the art of bending to avoid breaking."},
    {"The Loggers", "As the air turns cold, human intervention arrives with axes.", "A healthy tree is chopped down for timber and warmth.", "Only those hidden or spared by luck continue their journey.", "The forest is now sparse, a testament to the trials it faced."},
    {"The Deep Freeze", "Winter covers the world in a heavy, freezing blanket of snow.", "The final tree sheds every leaf, standing as a bare silhouette.", "All internal life is slowed to a crawl to survive the wind.", "This is the final test of endurance before the sun returns."},
    {"Spring Harvest", "Spring returns! The hero tree blooms with bright red fruit.", "After all the hardship, the final survivor stands triumphant.", "The farmer plucks the fruit, sits in the shade, and enjoys the harvest.", "The tree's long struggle has finally provided peace and sweetness."}
};

float clamp(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
float lerp(float a, float b, float t) { return a + (b - a) * clamp(t, 0.0f, 1.0f); }
float smoothstep(float e0, float e1, float x) { float t = clamp((x - e0)/(e1 - e0), 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
float randf() { return (float)rand() / (float)RAND_MAX; }
float dist3D(Vec3 a, Vec3 b) { return sqrtf((a.x-b.x)*(a.x-b.x) + (a.y-b.y)*(a.y-b.y) + (a.z-b.z)*(a.z-b.z)); }

float getHeight(float wX, float wZ) {
    float cx = wX + (TERRAIN_SIZE/2), cz = wZ + (TERRAIN_SIZE/2);
    int ix = (int)clamp(cx, 0, TERRAIN_SIZE-2), iz = (int)clamp(cz, 0, TERRAIN_SIZE-2);
    float h1 = lerp(terrain[ix][iz], terrain[ix+1][iz], cx - ix);
    float h2 = lerp(terrain[ix][iz+1], terrain[ix+1][iz+1], cx - ix);
    return lerp(h1, h2, cz - iz);
}

// --- RESET & INITIALIZATION ---
void initScene() {
    quadric = gluNewQuadric();
    srand(105 + (int)currentFrame); // Change seed slightly on reset for variety
    
    for(int x=0; x<TERRAIN_SIZE; x++) {
        for(int z=0; z<TERRAIN_SIZE; z++) {
            float nx = x * 0.1f, nz = z * 0.1f;
            terrain[x][z] = sinf(nx)*3.0f + cosf(nz*1.2f)*2.5f + sinf(nx*2+nz)*1.5f;
        }
    }
    
    // Plant seeds with a rigged destiny so exactly 1 survives
    for(int i=0; i<MAX_SEEDS; i++) {
        plants[i].alive = 1; plants[i].growth = 0.0f; plants[i].deathCause = 0;
        
        if (i == 0) plants[i].deathPhase = 99; // Hero tree lives forever
        else if (i <= 2) plants[i].deathPhase = 1; // Flood
        else if (i <= 4) plants[i].deathPhase = 2; // Crowding
        else if (i <= 6) plants[i].deathPhase = 3; // Drought
        else if (i <= 8) plants[i].deathPhase = 4; // Storm
        else plants[i].deathPhase = 5;             // Loggers

        if (i == 0) plants[i].pos = (Vec3){2.0f, 0, -2.0f}; // Hero is central
        else plants[i].pos = (Vec3){(randf()-0.5f)*45.0f, 0, (randf()-0.5f)*45.0f};
        plants[i].pos.y = getHeight(plants[i].pos.x, plants[i].pos.z);
        
        if(i > 0) {
            for(int j=0; j<i; j++) {
                if(dist3D(plants[i].pos, plants[j].pos) < 15.0f) { i--; break; }
            }
        }
    }
    for(int i=0; i<MAX_PARTICLES; i++) particles[i].life = 0;
    
    glEnable(GL_DEPTH_TEST); glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// --- DRAWING LOGIC ---
void drawTree(float len, float rad, int depth, float wind, int phase, int dead, int cause, float localT) {
    if (depth <= 0 || len < 0.1f || (dead && cause == 5 && depth < 7)) return;
    
    float bX = sinf(wind * PI) * (8 - depth) * (phase == 4 ? 5.5f : 1.5f);
    float bZ = cosf(wind * PI) * (8 - depth) * (phase == 4 ? 2.5f : 0.7f);
    glRotatef(bX, 1, 0, 0); glRotatef(bZ, 0, 0, 1);
    
    if(dead) glColor3f(0.4f, 0.35f, 0.3f);
    else glColor3f(0.3f - (8-depth)*0.02f, 0.2f - (8-depth)*0.01f, 0.1f);
    
    glPushMatrix(); glRotatef(-90.0f, 1, 0, 0); gluCylinder(quadric, rad, rad*0.7f, len, 6, 1); glPopMatrix();
    glTranslatef(0, len, 0);

    if (!dead && depth <= 2 && phase != 6 && phase != 5 && phase != 1) { 
        if (phase <= 2) glColor3f(0.2f, 0.6f, 0.2f); 
        else if (phase == 3) glColor3f(0.8f, 0.7f, 0.3f);          
        else if (phase == 4) glColor3f(0.6f, 0.3f, 0.1f); 
        else glColor3f(0.15f, 0.65f, 0.15f);       
        
        glutSolidSphere(depth * 0.7f, 5, 5);
        if (depth == 1 && phase == 7 && localT < 0.46f) { // Pluck logic
            glPushMatrix(); glTranslatef(0.4f,-0.4f,0.4f); glColor3f(0.9f,0.1f,0.1f); glutSolidSphere(0.4f,6,6); glPopMatrix();
        }
    }
    
    srand((int)(len * depth * 777)); 
    int b = (depth > 5) ? 2 : 3;
    for (int i=0; i<b; i++) {
        glPushMatrix(); glRotatef((360.0f/b)*i+(randf()*30.0f), 0,1,0); glRotatef(25.0f+(randf()*20.0f), 1,0,0);
        drawTree(len*0.75f, rad*0.7f, depth-1, wind, phase, dead, cause, localT);
        glPopMatrix();
    }
}

void drawHuman(float wT, int phase, float locT) {
    float hip = 0, knee = 0, armR = 0, armL = 0, yOff = 0; int apple = 0;
    
    if (phase == 0 || (phase == 7 && locT < 0.4f)) { 
        armR = sinf(wT * 15.0f) * 35.0f; armL = -armR;
        hip = sinf(wT * 15.0f) * 25.0f; knee = (cosf(wT * 15.0f) > 0) ? 30.0f : 0;
    } else if (phase == 7) {
        if (locT < 0.5f) { // Plucking
            armR = lerp(0.0f, 150.0f, (locT-0.4f)*10.0f); apple = (locT > 0.46f);
        } else if (locT < 0.65f) { // Sitting
            float s = (locT - 0.5f) / 0.15f;
            armR = lerp(150.0f, 60.0f, s); hip = lerp(0.0f, -85.0f, s);
            knee = lerp(0.0f, 90.0f, s); yOff = lerp(0.0f, -1.2f, s); apple = 1;
        } else { // Eating
            hip = -85.0f; knee = 90.0f; yOff = -1.2f; apple = 1;
            armR = 60.0f + sinf(wT * 8.0f) * 45.0f; armL = 10.0f;
        }
    }

    glTranslatef(0, yOff, 0);
    glColor3f(0.5f, 0.5f, 0.6f); glPushMatrix(); glTranslatef(0,2.5f,0); glScalef(1.2f,1.5f,0.6f); glutSolidCube(1.0f); glPopMatrix();
    glColor3f(0.9f, 0.7f, 0.5f); glPushMatrix(); glTranslatef(0, 3.8f + ((phase==7&&locT>=0.65f)?sinf(wT*4.0f)*0.04f:0), 0);
    glutSolidSphere(0.45f, 10, 10);
    glColor3f(0.8f, 0.7f, 0.2f); glTranslatef(0,0.3f,0); glRotatef(-90,1,0,0); gluCylinder(quadric,1.0f,0.2f,0.5f,12,1); glPopMatrix();

    glColor3f(0.8f, 0.6f, 0.4f);
    glPushMatrix(); glTranslatef(0.8f,3.0f,0); glRotatef(armR,1,0,0); glTranslatef(0,-0.8f,0); glScalef(0.35f,1.6f,0.35f); glutSolidCube(1.0f); 
    if (apple) { glColor3f(0.9f,0.1f,0.1f); glTranslatef(0,-0.6f,-0.4f); glutSolidSphere(0.6f, 8, 8); } glPopMatrix();
    glPushMatrix(); glTranslatef(-0.8f,3.0f,0); glRotatef(-armL,1,0,0); glTranslatef(0,-0.8f,0); glScalef(0.35f,1.6f,0.35f); glutSolidCube(1.0f); glPopMatrix();

    glColor3f(0.2f, 0.3f, 0.5f);
    glPushMatrix(); glTranslatef(0.4f,1.5f,0); glRotatef(-hip,1,0,0); glTranslatef(0,-0.7f,0); glScalef(0.45f,1.4f,0.45f); glutSolidCube(1.0f); glPopMatrix();
    glPushMatrix(); glTranslatef(-0.4f,1.5f,0); glRotatef(hip,1,0,0); glTranslatef(0,-0.7f,0); glScalef(0.45f,1.4f,0.45f); glutSolidCube(1.0f); glPopMatrix();
}

// --- MAIN LOOP ---
void render() {
    float glP = currentFrame / (TOTAL_FRAMES - 1);
    int ph = clamp((int)(glP * 8.0f), 0, 7);
    float lcT = (glP * 8.0f) - ph;
    float wind = sinf(currentFrame * 0.05f) * 0.5f + (ph == 4 ? 6.5f : 0.0f); 

    // Apply strict scripted death timeline
    for(int i=0; i<MAX_SEEDS; i++) {
        Plant* p = &plants[i];
        if (!p->alive) continue;
        p->growth = (ph == 0) ? lcT * 0.15f : clamp(0.15f + (glP * 0.85f), 0.15f, 1.0f);
        if (ph == p->deathPhase && lcT > 0.5f) { p->alive = 0; p->deathCause = p->deathPhase; p->deathTime = glP; }
    }

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); gluPerspective(50.0, (double)WIN_W / (double)WIN_H, 1.0, 300.0);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    
    // Dynamic Camera interpolating to Hero Tree at the end
    float cR = lerp(60.0f, 25.0f, smoothstep(0.0f, 1.0f, glP));
    float cA = glP * PI * 1.5f + PI/4.0f; 
    
    float targetX = 0, targetZ = 0;
    if (ph == 7) { 
        float zoomT = smoothstep(0.0f, 1.0f, lcT);
        targetX = lerp(0.0f, plants[0].pos.x, zoomT);
        targetZ = lerp(0.0f, plants[0].pos.z, zoomT);
        cR = lerp(25.0f, 12.0f, zoomT);
    }
    gluLookAt(targetX + cosf(cA)*cR, lerp(35.0f, 5.0f, smoothstep(0.0f, 1.0f, glP)), targetZ + sinf(cA)*cR, 
              targetX, 4.0, targetZ, 0, 1.0, 0); 
              
    glEnable(GL_LIGHTING); glEnable(GL_LIGHT0);
    float sA = glP * PI * 2.0f;
    GLfloat lPos[] = { cosf(sA)*50.0f, sinf(sA)*50.0f + 30.0f, 20.0f, 0.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, lPos);
    
    GLfloat amb[] = {0.3f, 0.3f, 0.35f, 1.0f}, diff[] = {0.8f, 0.8f, 0.8f, 1.0f};
    if (ph == 4) {
        if (!paused) lightning = (randf() < 0.05f) ? 1.0f : lerp(lightning, 0.0f, 0.08f); 
        amb[0]=0.02f+lightning*0.8f; amb[1]=0.05f+lightning*0.8f; amb[2]=0.12f+lightning*0.9f; 
        diff[0]=lightning; diff[1]=lightning; diff[2]=lightning;
    } else {
        lightning = 0.0f;
        if (ph == 1) { amb[0]=0.15f; amb[1]=0.2f; amb[2]=0.25f; diff[0]=0.4f; diff[1]=0.4f; diff[2]=0.5f; }
        else if (ph == 3) { amb[0]=0.5f; amb[1]=0.4f; amb[2]=0.2f; diff[0]=1.0f; diff[1]=0.8f; diff[2]=0.5f; }
        else if (ph >= 6) { amb[0]=0.6f; amb[1]=0.6f; amb[2]=0.7f; diff[0]=0.9f; diff[1]=0.9f; diff[2]=1.0f; }
    }
    glLightfv(GL_LIGHT0, GL_AMBIENT, amb); glLightfv(GL_LIGHT0, GL_DIFFUSE, diff);
    glClearColor(amb[0]*0.7f, amb[1]*0.7f, amb[2]*0.9f, 1.0f);

    Color tC = (ph<=2)?(Color){0.2f,0.5f,0.2f,1.0f} : (ph==3)?(Color){0.65f,0.55f,0.25f,1.0f} : (ph==4)?(Color){0.15f,0.25f,0.1f,1.0f} : (ph==5)?(Color){0.5f,0.6f,0.6f,1.0f} : (ph==6)?(Color){0.9f,0.95f,1.0f,1.0f} : (Color){0.25f,0.6f,0.2f,1.0f};                   
    glColor3f(tC.r, tC.g, tC.b);
    for(int z=0; z<TERRAIN_SIZE-1; z++) {
        glBegin(GL_TRIANGLE_STRIP);
        for(int x=0; x<TERRAIN_SIZE; x++) {
            float px = x-(TERRAIN_SIZE/2), pz1 = z-(TERRAIN_SIZE/2), pz2 = z+1-(TERRAIN_SIZE/2);
            float y1 = terrain[x][z], y2 = terrain[x][z+1];
            float dx = terrain[(x<TERRAIN_SIZE-1)?x+1:x][z] - terrain[(x>0)?x-1:x][z];
            float dz = terrain[x][(z<TERRAIN_SIZE-1)?z+1:z] - terrain[x][(z>0)?z-1:z];
            glNormal3f(-dx, 2.0f, -dz); glVertex3f(px, y1, pz1); glVertex3f(px, y2, pz2);
        }
        glEnd();
    }
    
    if (ph == 1) { 
        float wLvl = -2.0f + sinf(lcT * PI) * 5.0f; 
        glDisable(GL_LIGHTING); glColor4f(0.1f, 0.3f, 0.6f, 0.7f); 
        glBegin(GL_QUADS);
        glVertex3f(-TERRAIN_SIZE/2, wLvl, -TERRAIN_SIZE/2); glVertex3f(TERRAIN_SIZE/2, wLvl, -TERRAIN_SIZE/2);
        glVertex3f(TERRAIN_SIZE/2, wLvl, TERRAIN_SIZE/2); glVertex3f(-TERRAIN_SIZE/2, wLvl, TERRAIN_SIZE/2);
        glEnd(); glEnable(GL_LIGHTING);
    }

    if(ph == 1 || ph == 4 || ph == 6) {
        glDisable(GL_LIGHTING);
        for(int i=0; i<MAX_PARTICLES; i++) {
            Particle* p = &particles[i];
            if(p->life <= 0) {
                p->pos = (Vec3){(randf()-0.5f)*TERRAIN_SIZE, 20.0f+randf()*20.0f, (randf()-0.5f)*TERRAIN_SIZE};
                p->vel = (ph==4) ? (Vec3){wind*12.0f, -45.0f, 0} : (ph==6 ? (Vec3){wind*8.0f, -4.0f, 0} : (Vec3){wind*5.0f, -30.0f, 0});
                p->type = (ph==6); p->life = 1.0f;
            }
            if(!paused) {
                p->pos.x += p->vel.x * 0.05f * playSpeed; 
                p->pos.y += p->vel.y * 0.05f * playSpeed; 
                p->life -= 0.01f * playSpeed;
                if(p->pos.y < getHeight(p->pos.x, p->pos.z)) p->life = 0;
            }
            glPushMatrix(); glTranslatef(p->pos.x, p->pos.y, p->pos.z);
            if(p->type) { glColor4f(1,1,1,0.8f); glutSolidSphere(0.15f, 4, 4); }
            else { glColor4f(0.6f, 0.7f, 1.0f, ph==4?0.9f:0.6f); glBegin(GL_LINES); glVertex3f(0,0,0); glVertex3f(-p->vel.x*0.04f, -p->vel.y*0.04f, 0); glEnd(); }
            glPopMatrix();
        }
        glEnable(GL_LIGHTING);
    }

    for(int i=0; i<MAX_SEEDS; i++) {
        if (plants[i].growth > 0.01f) {
            float tD = (glP - plants[i].deathTime) * 8.0f; 
            if (!plants[i].alive && tD > 1.0f && plants[i].deathCause != 5) continue; 
            glPushMatrix(); glTranslatef(plants[i].pos.x, plants[i].pos.y, plants[i].pos.z);
            if (!plants[i].alive && plants[i].deathCause != 5) glTranslatef(0, -tD * 5.0f, 0);
            drawTree(6.0f * plants[i].growth, 0.8f * plants[i].growth, 7, wind, ph, !plants[i].alive, plants[i].deathCause, lcT);
            glPopMatrix();
        }
    }

    float fX = -100, fZ = 10.0f;
    if (ph == 0) { fX = lerp(-30.0f, 30.0f, lcT); fZ = 0.0f; }
    else if (ph == 7) { 
        float pr = clamp(lcT/0.4f, 0.0f, 1.0f); 
        fX = lerp(plants[0].pos.x + 20.0f, plants[0].pos.x + 1.2f, smoothstep(0, 1.0f, pr)); 
        fZ = lerp(plants[0].pos.z + 20.0f, plants[0].pos.z + 1.2f, smoothstep(0, 1.0f, pr)); 
    }
    
    if (fX > -40.0f && fX < 40.0f) {
        glPushMatrix(); glTranslatef(fX, getHeight(fX, fZ), fZ);
        if(ph == 0) glRotatef(90, 0, 1, 0); 
        else if (ph == 7 && lcT >= 0.4f) {
            float dx = fX - plants[0].pos.x; float dz = fZ - plants[0].pos.z;
            glRotatef(atan2f(dx, dz) * 180.0f / PI, 0, 1, 0); 
        } 
        else glRotatef(atan2f(plants[0].pos.x - fX, plants[0].pos.z - fZ) * 180.0f / PI, 0, 1, 0); 
        drawHuman(currentFrame * 0.01f, ph, lcT); 
        glPopMatrix();
    }

    // --- HUD AND PLAYBACK CONTROLS ---
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); gluOrtho2D(0, WIN_W, 0, WIN_H);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity(); glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING);
    
    // Bottom Subtitle Box
    glColor4f(0, 0, 0, 0.8f); glBegin(GL_QUADS); glVertex2f(20, 580); glVertex2f(1260, 580); glVertex2f(1260, 700); glVertex2f(20, 700); glEnd();
    glColor3f(1, 1, 1);
    glRasterPos2f(40, 675); for (int i=0; beats[ph].title[i]; i++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, beats[ph].title[i]);
    glRasterPos2f(300, 675); for (int i=0; beats[ph].l1[i]; i++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, beats[ph].l1[i]);
    glRasterPos2f(300, 650); for (int i=0; beats[ph].l2[i]; i++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, beats[ph].l2[i]);
    glRasterPos2f(300, 625); for (int i=0; beats[ph].l3[i]; i++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, beats[ph].l3[i]);
    glRasterPos2f(300, 600); for (int i=0; beats[ph].l4[i]; i++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, beats[ph].l4[i]);

    int aC = 0; for(int i=0; i<MAX_SEEDS; i++) if(plants[i].alive) aC++;
    char st[64]; snprintf(st, sizeof(st), "Survivors: %d / %d", aC, MAX_SEEDS);
    glRasterPos2f(1050, 675); for (int i=0; st[i]; i++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, st[i]);

    float tx = 100, ty = 30, tw = 1080, th = 15;
    glColor3f(0.2f, 0.2f, 0.2f); glBegin(GL_QUADS); glVertex2f(tx, ty); glVertex2f(tx+tw, ty); glVertex2f(tx+tw, ty+th); glVertex2f(tx, ty+th); glEnd();
    glColor3f(0.2f, 0.8f, 0.4f); glBegin(GL_QUADS); glVertex2f(tx, ty); glVertex2f(tx+tw*glP, ty); glVertex2f(tx+tw*glP, ty+th); glVertex2f(tx, ty+th); glEnd();
    
    // Top Left Playback HUD
    glColor4f(0, 0, 0, 0.6f); glBegin(GL_QUADS); glVertex2f(20, 20); glVertex2f(450, 20); glVertex2f(450, 100); glVertex2f(20, 100); glEnd();
    glColor3f(1, 1, 1);
    char hud[128]; snprintf(hud, sizeof(hud), "STATE: %s  |  SPEED: %.2fx", paused ? "PAUSED" : "PLAYING", playSpeed);
    glRasterPos2f(35, 75); for (int i=0; hud[i]; i++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_18, hud[i]);
    char ctrl[128] = "[SPACE] Play/Pause  |  [+] Faster  |  [-] Slower  |  [R] Restart";
    glRasterPos2f(35, 45); for (int i=0; ctrl[i]; i++) glutBitmapCharacter(GLUT_BITMAP_HELVETICA_12, ctrl[i]);

    glEnable(GL_DEPTH_TEST); glEnable(GL_LIGHTING); glPopMatrix(); glMatrixMode(GL_PROJECTION); glPopMatrix(); glMatrixMode(GL_MODELVIEW);
    
    glutSwapBuffers();
}

void timer(int v) {
    if (!paused) {
        currentFrame += playSpeed;
        if (currentFrame >= TOTAL_FRAMES - 1) currentFrame = TOTAL_FRAMES - 1;
    }
    glutPostRedisplay();
    glutTimerFunc(1000 / FPS, timer, 0); 
}

// --- INPUT BINDINGS ---
void keys(unsigned char key, int x, int y) { 
    if (key == ' ') paused = !paused; 
    if (key == '+' || key == '=') playSpeed = clamp(playSpeed * 2.0f, 0.25f, 16.0f);
    if (key == '-' || key == '_') playSpeed = clamp(playSpeed / 2.0f, 0.25f, 16.0f);
    if (key == 'r' || key == 'R') { currentFrame = 0; playSpeed = 1.0f; paused = 0; initScene(); }
    if (key == 'q' || key == 27) exit(0); 
}

int main(int argc, char **argv) {
    glutInit(&argc, argv);
    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH | GLUT_MULTISAMPLE);
    glutInitWindowSize(WIN_W, WIN_H);
    glutCreateWindow("Ecosystem Simulator: Interactive Controls");
    initScene(); 
    glutDisplayFunc(render); 
    glutKeyboardFunc(keys); 
    glutTimerFunc(0, timer, 0);
    glutMainLoop(); 
    return 0;
}