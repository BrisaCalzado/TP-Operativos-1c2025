#include <utils/utils.h>


int crear_conexion(char *ip, char* puerto) //pusimos el puerto como char a pesar de que en las consignas del TP dice que es un int. porque getaddrinfo usa char :)
{
	struct addrinfo hints;
	struct addrinfo *server_info;
	int err;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;

	
	err = getaddrinfo(ip, puerto, &hints, &server_info);
	//si falla el getaddrinfo
	if (err != 0) {
		perror("getaddrinfo");
		exit(EXIT_FAILURE);
	}

	// Ahora vamos a crear el socket.
	int socket_cliente = socket(server_info->ai_family,
                         server_info->ai_socktype,
                         server_info->ai_protocol);
	//en caso de que falle la creacion del socket					
	if (socket_cliente == -1) {
		perror("socket");
		freeaddrinfo(server_info);
		exit(EXIT_FAILURE);
		}
	// Conexion de socket

	err = connect(socket_cliente, server_info->ai_addr, server_info->ai_addrlen);

	if (err == -1) {
		perror("connect");
		freeaddrinfo(server_info);
		close(socket_cliente);
		exit(EXIT_FAILURE);
	}

	freeaddrinfo(server_info);

	return socket_cliente;
}

int iniciar_servidor(char* puerto, t_log* log, char* msj_server)
{
	int socket_servidor;
	struct addrinfo hints, *servinfo;
	int err;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	err= getaddrinfo(NULL, puerto, &hints, &servinfo);

	// Creamos el socket de escucha del servidor
	socket_servidor = socket(servinfo->ai_family,
                         servinfo->ai_socktype,
                         servinfo->ai_protocol);

	// Para problema "Address already in use" en reinicios rápidos (TP0)
	int opt = 1;
	
	setsockopt(socket_servidor, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
	// Asociamos el socket a un puerto
	err = bind(socket_servidor, servinfo->ai_addr, servinfo->ai_addrlen);

	if (err == -1) {
		perror("bind");
		freeaddrinfo(servinfo);
		close(socket_servidor);
		exit(EXIT_FAILURE);
	}

	// Escuchamos las conexiones entrantes
	err= listen(socket_servidor, SOMAXCONN);
	if (err == -1) {
		perror("listen");
		freeaddrinfo(servinfo);
		close(socket_servidor);
		exit(EXIT_FAILURE);
	}


	freeaddrinfo(servinfo);
	log_debug(log, "SERVER: %s", msj_server);

	return socket_servidor;
}

int esperar_cliente(int socket_servidor, t_log* log, char* msj)
{
	int socket_cliente = accept(socket_servidor, NULL, NULL);
	log_debug(log, "Se conecto un cliente: %s!", msj);

	if (socket_cliente == -1) {
		perror("accept");
		return -1;
	}

	return socket_cliente;
}

int enviar_codigo(int socket, int codigo) {
    return send(socket, &codigo, sizeof(int), 0);
}

int recibir_operacion(int socket_cliente)
{
	int cod_op;
	if(recv(socket_cliente, &cod_op, sizeof(int), MSG_WAITALL) > 0)
		return cod_op;
	else
	{
		close(socket_cliente);
		return -1;
	}
}

// Buffer ------------------------------------------------------------
/*t_buffer* crear_buffer() {
    t_buffer* buffer = malloc(sizeof(t_buffer));
    buffer->stream = NULL;
    buffer->size = 0;
    buffer->offset = 0;
    return buffer;
}prueba con offset Die 21/06*/ 

t_buffer* crear_buffer(){
	t_buffer* un_buffer = malloc(sizeof(t_buffer));
	un_buffer->size = 0;
	un_buffer->stream = NULL;
	return un_buffer;
}

void destruir_buffer (t_buffer* un_buffer){
	if(un_buffer->stream != NULL){
		free(un_buffer->stream);
	}
	free(un_buffer);
}

void cargar_info_buffer(t_buffer* un_buffer, void* info, int size_info){
	if(un_buffer->size == 0){
		un_buffer->stream = malloc(sizeof(int) + size_info);
		memcpy(un_buffer->stream, &size_info, sizeof(int));
		memcpy(un_buffer->stream + sizeof(int), info, size_info);
	}
	else{
		un_buffer->stream = realloc(un_buffer->stream, un_buffer->size + sizeof(int) + size_info);
		memcpy(un_buffer->stream + un_buffer->size, &size_info, sizeof(int));
		memcpy(un_buffer->stream + un_buffer->size + sizeof(int), info, size_info);
	}

	un_buffer->size += sizeof(int);
	un_buffer->size += size_info;
}

void cargar_int_buffer(t_buffer* un_buffer, int int_value){
	cargar_info_buffer(un_buffer, &int_value, sizeof(int));
}

void cargar_uint32_buffer(t_buffer* un_buffer, uint32_t un_value){
	cargar_info_buffer(un_buffer, &un_value, sizeof(uint32_t));
}

void cargar_string_buffer(t_buffer* un_buffer, char* un_string){
	cargar_info_buffer(un_buffer, un_string, strlen(un_string) + 1);
}
void cargar_bytes_buffer(t_buffer* un_buffer, void* bytes, uint32_t tamanio) {
    cargar_info_buffer(un_buffer, bytes, tamanio);
}

void* extraer_info_buffer(t_buffer* un_buffer){
	if(un_buffer->size == 0){ // el segmentation fault aparece acà no puede extraer el pid y el pc
		printf("\n[ERROR] Al intentar extraer contenido de un t_buffer vacío\n");
		exit(EXIT_FAILURE);
	}

	if(un_buffer->size < 0){
		printf("\n[ERROR] El t_buffer contiene un valor negativo\n");
		exit(EXIT_FAILURE);
	}

	int size_info;
	memcpy(&size_info, un_buffer->stream, sizeof(int));
	void* info = malloc(size_info);
	memcpy(info, un_buffer->stream + sizeof(int), size_info);

	int nuevo_size = un_buffer->size - sizeof(int) - size_info;
	if(nuevo_size == 0){
		un_buffer->size = 0;
		free(un_buffer->stream);
		un_buffer->stream = NULL;
		return info;
	}
	if(nuevo_size < 0){
		perror("\n[ERRO_INFO] BUFFER con tamaño negativo");
		exit(EXIT_FAILURE);
	}

	void *nuevo_stream = malloc(nuevo_size);
	memcpy(nuevo_stream, un_buffer->stream + sizeof(int) + size_info, nuevo_size);
	free(un_buffer->stream);
	un_buffer->size = nuevo_size;
	un_buffer->stream = nuevo_stream;

	return info;
}
char* extraer_bytes_buffer(t_buffer* un_buffer, uint32_t* tamanio) {
    // Sacar el tamaño de la info
    if (un_buffer->size == 0) {
        printf("\n[ERROR] Al intentar extraer contenido de un t_buffer vacío\n");
        exit(EXIT_FAILURE);
    }
    if (un_buffer->size < 0) {
        printf("\n[ERROR] El t_buffer contiene un valor negativo\n");
        exit(EXIT_FAILURE);
    }

    int size_info;
    memcpy(&size_info, un_buffer->stream, sizeof(int));

    char* bytes = malloc(size_info);
    memcpy(bytes, un_buffer->stream + sizeof(int), size_info);

    // Avanzar el stream del buffer, igual que en extraer_info_buffer:
    int nuevo_size = un_buffer->size - sizeof(int) - size_info;
    if(nuevo_size == 0){
        un_buffer->size = 0;
        free(un_buffer->stream);
        un_buffer->stream = NULL;
    } else if(nuevo_size < 0){
        perror("\n[ERROR_INFO] BUFFER con tamaño negativo");
        exit(EXIT_FAILURE);
    } else {
        void *nuevo_stream = malloc(nuevo_size);
        memcpy(nuevo_stream, un_buffer->stream + sizeof(int) + size_info, nuevo_size);
        free(un_buffer->stream);
        un_buffer->size = nuevo_size;
        un_buffer->stream = nuevo_stream;
    }

    // Devolver el tamaño por parámetro
    *tamanio = size_info;
    return bytes;
}


int extraer_int_buffer(t_buffer* un_buffer){
	int* un_entero = extraer_info_buffer(un_buffer);
	int valor_retorno = *un_entero;
	free(un_entero);
	return valor_retorno;
}

char* extraer_string_buffer(t_buffer* un_buffer){
	char* un_string = extraer_info_buffer(un_buffer);
	return un_string;
}

uint32_t extraer_uint32_buffer(t_buffer* buffer){
    if (buffer->offset + sizeof(uint32_t) > buffer->size) {
        printf("\n[ERROR] Buffer overflow al extraer uint32\n");
        exit(EXIT_FAILURE);
    }
    uint32_t valor;
    memcpy(&valor, buffer->stream + buffer->offset, sizeof(uint32_t));
    buffer->offset += sizeof(uint32_t);
    return valor;
}

// Paquete -----------------------------------------------------

t_paquete* crear_paquete(op_code code_op, t_buffer* un_buffer){
	t_paquete* un_paquete = malloc(sizeof(t_paquete));
	un_paquete->codigo_operacion = code_op;
	un_paquete->buffer = un_buffer ? un_buffer : crear_buffer(); // Si buffer es NULL, creá uno vacío
	return un_paquete;
}

void destruir_paquete(t_paquete* un_paquete){
	destruir_buffer(un_paquete->buffer);
	free(un_paquete);
}

void* serializar_paquete(t_paquete* un_paquete){
	int size_dato = un_paquete->buffer->size + 2*sizeof(int);
	void* dato = malloc(size_dato);
	int desplazamiento = 0;

	memcpy(dato + desplazamiento, &(un_paquete->codigo_operacion), sizeof(int));
	desplazamiento += sizeof(int);
	memcpy(dato + desplazamiento, &(un_paquete->buffer->size), sizeof(int));
	desplazamiento += sizeof(int);
	memcpy(dato + desplazamiento, un_paquete->buffer->stream, un_paquete->buffer->size);
	desplazamiento += un_paquete->buffer->size;

	return dato;
}

void enviar_paquete(t_paquete* paquete, int conexion){
	void* a_enviar = serializar_paquete(paquete);

	int bytes = paquete->buffer->size + 2*sizeof(int);
	send(conexion, a_enviar, bytes, 0);

	free(a_enviar);
}

t_paquete* recibir_paquete(int socket_cliente) {
    t_paquete* paquete = malloc(sizeof(t_paquete));

    // Recibir el código de operación
    if (recv(socket_cliente, &(paquete->codigo_operacion), sizeof(int), MSG_WAITALL) <= 0) {
        free(paquete);
        return NULL;
    }

    // Recibir el tamaño del buffer
    paquete->buffer = malloc(sizeof(t_buffer));
    if (recv(socket_cliente, &(paquete->buffer->size), sizeof(int), MSG_WAITALL) <= 0) {
        free(paquete->buffer);
        free(paquete);
        return NULL;
    }

    // Recibir el contenido del buffer
    if (paquete->buffer->size > 0) {
        paquete->buffer->stream = malloc(paquete->buffer->size);
        if (recv(socket_cliente, paquete->buffer->stream, paquete->buffer->size, MSG_WAITALL) <= 0) {
            destruir_paquete(paquete);
            return NULL; }
    } else {
        paquete->buffer->stream = NULL;
    }

    return paquete;
}

// Handshakes
void enviar_handshake_io(int conexion, char* nombre_io) {
    t_buffer* buffer_handshake = crear_buffer();
    cargar_string_buffer(buffer_handshake, nombre_io);

    t_paquete* paquete = crear_paquete(HANDSHAKE_IO, buffer_handshake);
    enviar_paquete(paquete, conexion);

    destruir_paquete(paquete);
}


void enviar_handshake_cpu(int conexion, int id_cpu) {
    t_buffer* buffer_handshake = crear_buffer();
    
    //Cargar el ID de la CPU en el buffer 
    cargar_uint32_buffer(buffer_handshake, id_cpu);  // Usamos uint32 como en el enunciado
    
    //Crear y enviar el paquete 
    t_paquete* paquete = crear_paquete(HANDSHAKE_CPU, buffer_handshake);
    enviar_paquete(paquete, conexion);
    
    // Liberar recursos 
    destruir_paquete(paquete);
}

	//harcodeo el tamanio?
void enviar_handshake_kernel(int conexion, int tamanio) {
    t_buffer* buffer_handshake = crear_buffer();
    //cargar_string_buffer(buffer_handshake, tamanio);
	cargar_uint32_buffer(buffer_handshake, tamanio);

    t_paquete* paquete = crear_paquete(HANDSHAKE_KERNEL, buffer_handshake);
    enviar_paquete(paquete, conexion);

    destruir_paquete(paquete);
}