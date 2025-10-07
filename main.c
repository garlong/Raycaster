
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <math.h>
#include <SDL.h>

#define pi 3.14159265359
#define pi_d 6.28318530718
#define pi_90 1.570796327
#define pi_270 4.71238898

#define WINDOW_WIDTH 640
#define WINDOW_HEIGHT 480
#define CELL_SIZE 25

#define PLAYER_FOV (double)(to_radians(90))
#define PLAYER_MOVESPEED 5
#define PLAYER_TURNSPEED (double )(pi / 90)
#define PLAYER_DIR_GRAPHIC_SIZE 30

#define RAY_ANGLE_INCREMENT (double )(PLAYER_FOV / WINDOW_HEIGHT)

#define MAP_SIZE 16
int MAP_DATA[MAP_SIZE][MAP_SIZE] = {
{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1},
{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1},
{1, 0, 0, 3, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 1},
{1, 0, 0, 0, 0, 0, 0, 2, 1, 0, 0, 0, 1, 0, 0, 1},
{1, 0, 0, 0, 0, 0, 0, 2, 1, 1, 0, 0, 0, 0, 0, 1},
{1, 0, 0, 0, 1, 0, 0, 2, 1, 1, 0, 0, 0, 0, 0, 1},
{1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1},
{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1}, 
{1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 0, 1},
{1, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 1},
{1, 0, 0, 2, 2, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 1},
{1, 0, 0, 0, 0, 0, 0, 4, 0, 0, 0, 0, 0, 0, 0, 1},
{1, 0, 0, 0, 0, 0, 0, 4, 0, 0, 1, 1, 1, 0, 0, 1},
{1, 0, 0, 0, 3, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1},
{1, 0, 0, 0, 3, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1},
{1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1}
};

struct state {
    SDL_Window* window;
    SDL_Renderer* render;
    bool quit;
    int RENDER_MODE;
};

struct position {
    double x;
    double y;
};

struct position_int {
    int x;
    int y;
};

struct player {
    struct position pos;
    double angle;
};

enum dir_quad {
    TR, BR, BL, TL
};

struct ray {
    double dist_euclid; // Euclidian distance
    double dist; // Perpendicular distance
    int wall;
    int side;
    struct position* path;
};

struct grid_draw {
    bool path;
    bool ray;
};

int get_map_data(int x, int y) { return MAP_DATA[y][x]; }
bool collision_check(int x, int y) { return (MAP_DATA[y][x] > 0 ? true : false); }

/*
* Render a crosshair
*
*/
void render_crosshair(struct state* state) {
    // 4 pixels x 4 pixels

    int x_mid = WINDOW_WIDTH / 2;
    int y_mid = WINDOW_HEIGHT / 2;
    SDL_Rect mid = {x_mid, y_mid, 2, 2};
    SDL_Rect width = {x_mid - 6, y_mid, 16, 4};
    SDL_Rect height = {x_mid, y_mid - 6, 4, 16};

    SDL_SetRenderDrawColor(state->render, 0, 255, 0, 255);
    SDL_RenderFillRect(state->render, &width);
    SDL_RenderFillRect(state->render, &height);

    SDL_SetRenderDrawColor(state->render, 255, 255, 255, 255);
    SDL_RenderFillRect(state->render, &mid);
}

double to_radians(double angle) {
    return ((angle * pi) / 180);
}

/*
* Function that casts a ray from player position
* @angle - angle to fire from player
* @player - player struct
* @grid_trace - use if ray casting from grid view
*/
struct ray cast_ray(double angle, struct state* state, struct player* player, struct grid_draw grid_options ) {
    struct ray ray;
    double distance_f = 0; // Final distance
    struct position_int paths[WINDOW_WIDTH * 60];
    
    // Get direction of angle
    int l_or_r = cos(angle) < 0 ? 0 : 1; int u_or_d = sin(angle) > 0 ? 0 : 1; 
    
    // fire beam in x, y direction
    double x_beam, y_beam;
    x_beam = l_or_r == 0 ? (floor( player->pos.x / CELL_SIZE )) * CELL_SIZE : (ceil( player->pos.x / CELL_SIZE )) * CELL_SIZE;
    y_beam = u_or_d == 0 ? (floor( player->pos.y / CELL_SIZE )) * CELL_SIZE : (ceil( player->pos.y / CELL_SIZE )) * CELL_SIZE;

    // Map index to check
    int map_x, map_y; 
    map_x = player->pos.x / CELL_SIZE;
    map_y = player->pos.y / CELL_SIZE;

    // How much hypotenuse changes when moving one unit x and y
    double dh_x = fabs(CELL_SIZE / cos(angle));
    double dh_y = fabs(CELL_SIZE / sin(angle));

    // Init hypotenuse distance
    double b_x_hypo = fabs(x_beam - player->pos.x) / fabs(cos(angle)); 
    double b_y_hypo = fabs(y_beam - player->pos.y) / fabs(sin(angle));

    bool hit = false;
    int side = 0;
    int path_c = 0;
    while(!hit) {

        // Trace Path
        if(grid_options.path) {
            SDL_Rect highlight = {map_x * CELL_SIZE, map_y * CELL_SIZE, CELL_SIZE / 2, CELL_SIZE / 2};
            SDL_SetRenderDrawColor(state->render, 173, 216, 230, 255);
            SDL_RenderFillRect(state->render, &highlight);
        }


        // Check for collision
        if(MAP_DATA[map_y][map_x] > 0) {
            hit = true;
            int wall_data = get_map_data(map_x, map_y);

            if(grid_options.ray) {
                // Highlight
                SDL_Rect highlight = {map_x * CELL_SIZE, map_y * CELL_SIZE, CELL_SIZE / 2, CELL_SIZE / 2};
                SDL_SetRenderDrawColor(state->render, 255, 182, 193, 255);
                SDL_RenderFillRect(state->render, &highlight);

                // Draw hypotenuse
                double ray_x = distance_f * fabs(cos(angle));
                double ray_y = distance_f * fabs(sin(angle));

                ray_x = l_or_r == 0 ? player->pos.x - ray_x: player->pos.x + ray_x;
                ray_y = u_or_d == 0 ? player->pos.y - ray_y: player->pos.y + ray_y;   

                SDL_SetRenderDrawColor(state->render, 128, 0, 128, 255);
                SDL_RenderDrawLine(state->render, player->pos.x, player->pos.y, ray_x, ray_y); 
            }

            ray.dist_euclid = distance_f; // Fisheye *fix*
            ray.dist = side == 0 ? (b_x_hypo - dh_x) : (b_y_hypo - dh_y);
            ray.wall = wall_data;
            ray.side = side;
            ray.path = paths;

            return ray;
        } else {
            if(b_x_hypo < b_y_hypo) {
                map_x += l_or_r == 0 ? -1 : 1;
                distance_f = b_x_hypo;
                b_x_hypo += dh_x;
                side = 0;
            } else {
                map_y += u_or_d == 0 ? -1 : 1;
                distance_f = b_y_hypo;
                b_y_hypo += dh_y;
                side = 1;
            }

            path_c += 1;
        }
    }

}
/*
* Raycast Function
*/
void raycast(struct state* state, struct player* player) {
    double fov_h = PLAYER_FOV / 2;
    /*
    * Calc starting angle
    * angle range from [0, 2π]
    */ 
    double r_angle = player->angle + fov_h; // left to right
    struct ray ray;
    struct grid_draw draw_options = {false, false};

    for(int ray_count = 0; ray_count < WINDOW_WIDTH; ray_count++) {
        ray = cast_ray(r_angle, state, player, draw_options);
        // Render
        int wall_height = floor(WINDOW_HEIGHT * 2 / ray.dist);
        int draw_start = -wall_height / 2 + WINDOW_HEIGHT / 2; if(draw_start < 0) draw_start = 0;
        int draw_end = wall_height / 2 + WINDOW_HEIGHT / 2; if(draw_end >= WINDOW_HEIGHT) draw_end = WINDOW_HEIGHT - 1;
        
        SDL_SetRenderDrawColor(state->render, 135, 206, 235, 255);
        SDL_RenderDrawLine(state->render, ray_count, 0, ray_count, draw_start);

        // Wall
        switch(ray.wall) {
            case 1: 
                // red
                if(ray.side == 0) {
                    SDL_SetRenderDrawColor(state->render, 255, 0, 60, 255);    
                } else {
                    SDL_SetRenderDrawColor(state->render, 128, 0, 30, 255);
                }
                break;

            case 2: 
                // green
                if(ray.side == 0) {
                    SDL_SetRenderDrawColor(state->render, 0, 255, 0, 255);
                } else {
                    SDL_SetRenderDrawColor(state->render, 0, 128, 0, 255);
                }
                break;

            case 3: 
                // blue
                if(ray.side == 0) {
                    SDL_SetRenderDrawColor(state->render, 0, 0, 255, 255); 
                } else {
                    SDL_SetRenderDrawColor(state->render, 0, 0, 128, 255);
                }
                break;


            case 4: 
                // orange
                if(ray.side == 0) {
                    SDL_SetRenderDrawColor(state->render, 255, 69, 0, 255); 
                } else {
                    SDL_SetRenderDrawColor(state->render, 128, 34, 0, 255); 
                }
                break;

            default: 
                // yellow
                if(ray.side == 0) {
                    SDL_SetRenderDrawColor(state->render, 255, 255, 0, 255); 
                } else {
                    SDL_SetRenderDrawColor(state->render, 128, 128, 0, 255); 
                }
                break; 
        }
        SDL_RenderDrawLine(state->render, ray_count, draw_start - wall_height, ray_count, draw_end);

        SDL_SetRenderDrawColor(state->render, 128, 128, 128, 255);
        SDL_RenderDrawLine(state->render, ray_count, draw_end, ray_count, WINDOW_HEIGHT);

        // Decrement angle  
        r_angle -= RAY_ANGLE_INCREMENT;
    }
}

/*
* Function to render grid:
* state: state struct
* player: player struct
* rays: set to NULL if you don't want to render intersection and trail
*/
void render_grid(struct state* state, struct player* player) {
    SDL_SetRenderDrawColor(state->render, 128, 128, 128, SDL_ALPHA_OPAQUE);

    // Grid background
    for(int y = 0; y < MAP_SIZE; y++) {
        for(int x = 0; x < MAP_SIZE; x++) {
            switch(MAP_DATA[y][x]) {
                case 0: SDL_SetRenderDrawColor(state->render, 255, 255, 255, SDL_ALPHA_OPAQUE); break;
                case 1: SDL_SetRenderDrawColor(state->render, 255, 0, 0,SDL_ALPHA_OPAQUE); break;
                case 2: SDL_SetRenderDrawColor(state->render, 0, 255, 0,SDL_ALPHA_OPAQUE); break;
                case 3: SDL_SetRenderDrawColor(state->render, 0, 0, 255,SDL_ALPHA_OPAQUE); break;
                case 4: SDL_SetRenderDrawColor(state->render, 0, 0, 0,SDL_ALPHA_OPAQUE); break;
                default: SDL_SetRenderDrawColor(state->render, 255, 255, 0,SDL_ALPHA_OPAQUE); break;
            }
            SDL_Rect cell = {x * CELL_SIZE, y * CELL_SIZE, CELL_SIZE, CELL_SIZE};
            SDL_RenderFillRect(state->render, &cell);
        }
    }

    // Grid lines
    SDL_SetRenderDrawColor(state->render, 128, 128, 128, SDL_ALPHA_OPAQUE);
    for (int x = 1; x < MAP_SIZE; x++) {
        SDL_RenderDrawLine(state->render, x * CELL_SIZE, 0, x * CELL_SIZE, MAP_SIZE * CELL_SIZE); // Vertical
    }

    for (int y = 1; y < MAP_SIZE; y++) {
        SDL_RenderDrawLine(state->render, 0, y * CELL_SIZE, MAP_SIZE * CELL_SIZE, y* CELL_SIZE); // Horizontal
    }

    // Player
    SDL_Rect player_rect = {player->pos.x - (CELL_SIZE / 4), player->pos.y - (CELL_SIZE / 4), CELL_SIZE / 2, CELL_SIZE / 2};
    SDL_SetRenderDrawColor(state->render, 255, 0, 0, 255);
    SDL_RenderFillRect(state->render, &player_rect);

    // Player Direction
    SDL_SetRenderDrawColor(state->render, 0, 255, 255, 255);
    SDL_RenderDrawLine(state->render, player->pos.x, player->pos.y, player->pos.x + (cos(player->angle) * PLAYER_DIR_GRAPHIC_SIZE), player->pos.y - (sin(player->angle) * PLAYER_DIR_GRAPHIC_SIZE));

    // Cast rays for tracing
    double fov_h = PLAYER_FOV / 2;
    double r_angle = player->angle + fov_h; // left to right
    struct ray ray;
    struct grid_draw draw_options = {false, true};
     
    for(int ray_count = 0; ray_count < WINDOW_WIDTH; ray_count++) {
        ray = cast_ray(r_angle, state, player, draw_options);
        r_angle -= RAY_ANGLE_INCREMENT;
    }
}

int main(int argc, char* argv[]) {
    struct state state = {NULL, NULL, false, 0};
    struct player player = {{205, 213}, 0};

    if(SDL_Init(SDL_INIT_VIDEO) < 0) {
        printf("SDL:: failed to initalize: %s\n", SDL_GetError());
        return 1;
    }

    state.window = SDL_CreateWindow("RAYCAST DEMO", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED, WINDOW_WIDTH, WINDOW_HEIGHT, SDL_WINDOW_SHOWN);
    if(state.window == NULL) {
        printf("SDL:: Window could not be created! %s\n", SDL_GetError());
    }

    state.render = SDL_CreateRenderer(state.window, -1, SDL_RENDERER_ACCELERATED );
    if(state.render == NULL) {
        printf("SDL:: Renderer could not be created! %s\n", SDL_GetError());
    }

    // Game Loop
    SDL_Event e;
    double dx; double dy;

    while(!state.quit) {
        while(SDL_PollEvent(&e)) {
            if(e.type == SDL_QUIT) {
                state.quit = true;
            } else if(e.type == SDL_KEYDOWN) {
                switch(e.key.keysym.sym) {
                    case SDLK_w:
                        dx = cos(player.angle) * PLAYER_MOVESPEED;
                        dy = sin(player.angle) * PLAYER_MOVESPEED;

                        if(!collision_check((int )((player.pos.x + dx) / CELL_SIZE), (int )((player.pos.y - dy) / CELL_SIZE))) {
                            player.pos.x += cos(player.angle) * PLAYER_MOVESPEED;
                            player.pos.y -= sin(player.angle) * PLAYER_MOVESPEED;
                        }
                        break;

                    case SDLK_s:
                        dx = cos(player.angle) * PLAYER_MOVESPEED;
                        dy = sin(player.angle) * PLAYER_MOVESPEED;

                        if(!collision_check((int )((player.pos.x + dx) / CELL_SIZE), (int )((player.pos.y + dy) / CELL_SIZE))) {
                            player.pos.x -= cos(player.angle) * PLAYER_MOVESPEED;
                            player.pos.y += sin(player.angle) * PLAYER_MOVESPEED;
                        }

                        break;

                    case SDLK_a:
                            player.angle += PLAYER_TURNSPEED; break;
     

                    case SDLK_d:
                            player.angle -= PLAYER_TURNSPEED; break;
 

                    case SDLK_1: state.RENDER_MODE = 0; break;
                    case SDLK_2: state.RENDER_MODE = 1; break;
                }
            }
        }

        SDL_SetRenderDrawColor(state.render, 0, 0, 0, 255);
        SDL_RenderClear(state.render);

        switch(state.RENDER_MODE) {
            case 0: raycast(&state, &player); break;
            case 1: render_grid(&state, &player); break;
            case 3: break;
        }

        render_crosshair(&state);
        SDL_RenderPresent(state.render);
    }

    SDL_DestroyWindow(state.window);
    SDL_Quit();
    return 0;
}