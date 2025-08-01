# The SysOps Team TP

## Despliegue

1. Abrir VM y fijarse la IP con: 

```bash
ifconfig
```

2. En powershell:

Conectarse a la VM para poder clonar los repositorios
de forma más cómoda. Hay que cambiar X e Y por la ip 
correspondiente a la VM.

```bash
ssh utnso@192.168.XXX.YYY
```

Instalar la biblioteca [so-commons-library] de la cátedra:

```bash
git clone https://github.com/sisoputnfrba/so-commons-library
cd so-commons-library
make debug
make install
```

Clonar el repo del TP:

```bash
git clone https://github.com/sisoputnfrba/tp-2025-1c-The-SysOps-Team.git
```

**¡Asegurarse de que el Token no se copie con espacios!**

Usuario:

Token: 

3. Dentro de la VM, en el TP, cambiar las IP de Kernel y Memoria
según la IP de de la VM en la que se vayan a ejecutar.

Primero hacer:

```bash
chmod +x $(find . -type f -name "*.sh")
```

Y después:

```bash
./configurar.sh IP_KERNEL 192.168.XXX.YYY
```


```bash
./configurar.sh IP_MEMORIA 192.168.XXX.YYY
```

4. Abrir Putty y conectarse a la IP de la VM usando SSH y el puerto 22.
Lo último viene por defecto, solo hay q poner bien el número de IP.

Darle a Accept

Login as: utnso

Password: utnso

Click derecho y duplicar las terminales de putty.

## Comandos útiles

  Para ver swap/dumps: hexdump -C swapfile.bin
  
  Eliminar nuestro repo: rm -rf tp-2025...
  
  Ver logs (en carpeta de logs): less memoria.log / tail -f memoria.log
  
  Cambiar script: vi <script> | Luego "a", modifico, Esc, ":wq", Enter.
  

## Compilación y ejecución

Dentro de cada módulo usar los archivos .sh con el nombre de cada prueba.

Pruebas:
- corto_plazo
- myl_plazo
- swap
- cache
- tlb
- estabilidad_gral

Los módulos tienen que levantarse en este orden:
- Memoria
- Kernel
- I/O
- CPU
